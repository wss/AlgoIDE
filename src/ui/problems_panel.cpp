#include "ui/problems_panel.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QPushButton>
#include <QSet>
#include <QShortcut>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QVBoxLayout>

#include <algorithm>

#include "ui/problem_filter_model.h"
#include "ui/problem_item_delegate.h"
#include "ui/problem_list_model.h"

namespace alg {

ProblemsPanel::ProblemsPanel(QWidget* parent) : QWidget(parent) {
  setObjectName(QStringLiteral("sidePanel"));

  auto* title = new QLabel(tr("题库"), this);
  title->setObjectName(QStringLiteral("panelTitle"));
  auto* titleRow = new QHBoxLayout;
  titleRow->setContentsMargins(0, 0, 0, 0);
  titleRow->addWidget(title);
  titleRow->addStretch(1);
  refreshButton_ = new QPushButton(tr("刷新"), this);
  refreshButton_->setObjectName(QStringLiteral("refreshProblemsButton"));
  refreshButton_->setFlat(true);
  refreshButton_->setToolTip(tr("重新拉取题目列表（离线时仍可用本地缓存）"));
  titleRow->addWidget(refreshButton_);

  searchEdit_ = new QLineEdit(this);
  searchEdit_->setObjectName(QStringLiteral("problemSearchEdit"));
  searchEdit_->setPlaceholderText(tr("搜索题号 / 中英文标题 / slug"));
  searchEdit_->setClearButtonEnabled(true);
  auto* clearShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), searchEdit_);
  clearShortcut->setContext(Qt::WidgetShortcut);
  connect(clearShortcut, &QShortcut::activated, searchEdit_, &QLineEdit::clear);

  difficultyBox_ = new QComboBox(this);
  difficultyBox_->setObjectName(QStringLiteral("difficultyFilterCombo"));
  difficultyBox_->addItems({tr("全部难度"), tr("简单"), tr("中等"), tr("困难")});
  difficultyBox_->setMinimumWidth(96);
  tagBox_ = new QComboBox(this);
  tagBox_->setObjectName(QStringLiteral("tagFilterCombo"));
  tagBox_->addItem(tr("全部标签"), QString());
  tagBox_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
  auto* clearButton = new QPushButton(tr("清空"), this);
  clearButton->setObjectName(QStringLiteral("clearProblemFiltersButton"));
  clearButton->setFlat(true);
  clearButton->setToolTip(tr("清空关键词、难度和标签筛选"));
  auto* filterRow = new QHBoxLayout;
  filterRow->setContentsMargins(0, 0, 0, 0);
  filterRow->setSpacing(8);
  filterRow->addWidget(difficultyBox_);
  filterRow->addWidget(tagBox_, 1);
  filterRow->addWidget(clearButton);

  progressLabel_ = new QLabel(this);
  progressLabel_->setObjectName(QStringLiteral("listProgress"));
  progressLabel_->hide();

  listModel_ = new ProblemListModel(this);
  filterModel_ = new ProblemFilterModel(this);
  filterModel_->setSourceModel(listModel_);
  listView_ = new QListView(this);
  listView_->setObjectName(QStringLiteral("problemList"));
  listView_->setModel(filterModel_);
  listView_->setItemDelegate(new ProblemItemDelegate(listView_));
  listView_->setEditTriggers(QAbstractItemView::NoEditTriggers);
  listView_->setSelectionMode(QAbstractItemView::SingleSelection);
  listView_->setUniformItemSizes(true);
  listView_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
  listView_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  listView_->setMouseTracking(true);
  listView_->installEventFilter(this);

  auto* emptyPage = new QWidget(this);
  auto* emptyLayout = new QVBoxLayout(emptyPage);
  emptyLayout->addStretch(1);
  auto* emptyText = new QLabel(tr("未找到匹配题目\n试试清空关键词、难度或标签筛选"), emptyPage);
  emptyText->setObjectName(QStringLiteral("problemListEmptyHint"));
  emptyText->setAlignment(Qt::AlignCenter);
  emptyText->setWordWrap(true);
  emptyLayout->addWidget(emptyText);
  auto* emptyClear = new QPushButton(tr("清空筛选"), emptyPage);
  emptyClear->setObjectName(QStringLiteral("emptyProblemFiltersButton"));
  emptyLayout->addWidget(emptyClear, 0, Qt::AlignCenter);
  emptyLayout->addStretch(1);

  contentStack_ = new QStackedWidget(this);
  contentStack_->setObjectName(QStringLiteral("problemContentStack"));
  contentStack_->addWidget(listView_);
  contentStack_->addWidget(emptyPage);

  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(10, 8, 10, 0);
  layout->setSpacing(8);
  layout->addLayout(titleRow);
  layout->addWidget(searchEdit_);
  layout->addLayout(filterRow);
  layout->addWidget(progressLabel_);
  layout->addWidget(contentStack_, 1);

  connect(searchEdit_, &QLineEdit::textChanged, filterModel_, &ProblemFilterModel::setKeyword);
  connect(searchEdit_, &QLineEdit::returnPressed, this, [this]() {
    updateEmptyState();
    listView_->setFocus(Qt::OtherFocusReason);
  });
  connect(difficultyBox_, &QComboBox::currentIndexChanged, this, &ProblemsPanel::onDifficultyIndex);
  connect(tagBox_, &QComboBox::currentIndexChanged, this, [this](int index) {
    const QString key = index >= 0 ? tagBox_->itemData(index).toString() : QString();
    filterModel_->setTags(key.isEmpty() ? QStringList() : QStringList{key});
    updateEmptyState();
  });
  connect(refreshButton_, &QPushButton::clicked, this, [this]() { emit refreshRequested(true); });
  connect(clearButton, &QPushButton::clicked, this, &ProblemsPanel::clearFilters);
  connect(emptyClear, &QPushButton::clicked, this, &ProblemsPanel::clearFilters);
  connect(listView_, &QListView::clicked, this, &ProblemsPanel::activate);
  connect(filterModel_, &QAbstractItemModel::rowsInserted, this, &ProblemsPanel::updateEmptyState);
  connect(filterModel_, &QAbstractItemModel::rowsRemoved, this, &ProblemsPanel::updateEmptyState);
  connect(filterModel_, &QAbstractItemModel::modelReset, this, &ProblemsPanel::updateEmptyState);
  connect(filterModel_, &QAbstractItemModel::layoutChanged, this, &ProblemsPanel::updateEmptyState);
  updateEmptyState();
}

void ProblemsPanel::activate(const QModelIndex& index) {
  const QString slug = filterModel_->data(index, ProblemListModel::TitleSlugRole).toString();
  if (!slug.isEmpty()) emit problemSelected(slug);
}

bool ProblemsPanel::eventFilter(QObject* watched, QEvent* event) {
  if (watched == listView_ && event->type() == QEvent::KeyPress) {
    const auto* key = static_cast<QKeyEvent*>(event);
    if (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) {
      activate(listView_->currentIndex());
      return true;
    }
  }
  return QWidget::eventFilter(watched, event);
}

void ProblemsPanel::clearFilters() {
  searchEdit_->clear();
  difficultyBox_->setCurrentIndex(0);
  tagBox_->setCurrentIndex(0);
  filterModel_->setKeyword(QString());
  filterModel_->setDifficulty(QString());
  filterModel_->setTags({});
  updateEmptyState();
  searchEdit_->setFocus(Qt::OtherFocusReason);
}

void ProblemsPanel::updateEmptyState() {
  const int count = filterModel_->rowCount();
  contentStack_->setCurrentIndex(count > 0 ? 0 : 1);
  if (count > 0 && !listView_->currentIndex().isValid())
    listView_->setCurrentIndex(filterModel_->index(0, 0));
}

void ProblemsPanel::setProblems(QVector<Problem> problems) {
  listModel_->setProblems(std::move(problems));
  rebuildAvailableTags();
  progressLabel_->hide();
  updateEmptyState();
}

void ProblemsPanel::rebuildAvailableTags() {
  struct TagEntry {
    QString key;
    QString label;
  };
  QVector<TagEntry> entries;
  QSet<QString> seen;
  for (int row = 0; row < listModel_->rowCount(); ++row) {
    const Problem* problem = listModel_->problemAt(row);
    if (!problem) continue;
    for (const ProblemTag& tag : problem->tags) {
      const QString key = !tag.slug.isEmpty() ? tag.slug : tag.name;
      if (key.isEmpty() || seen.contains(key.toLower())) continue;
      seen.insert(key.toLower());
      const QString label = !tag.translatedName.isEmpty()
                                ? tag.translatedName
                                : (!tag.name.isEmpty() ? tag.name : tag.slug);
      entries.push_back({key, label});
    }
  }
  std::sort(entries.begin(), entries.end(), [](const TagEntry& a, const TagEntry& b) {
    const int labelOrder = QString::compare(a.label, b.label, Qt::CaseInsensitive);
    return labelOrder != 0 ? labelOrder < 0 : a.key < b.key;
  });

  const QString selected = availableTagKeys_.value(tagBox_->currentIndex());
  availableTagKeys_ = {QString()};
  {
    const QSignalBlocker blocker(tagBox_);
    tagBox_->clear();
    tagBox_->addItem(tr("全部标签"), QString());
    for (const TagEntry& entry : entries) {
      availableTagKeys_ << entry.key;
      tagBox_->addItem(entry.label, entry.key);
    }
    int restore = 0;
    for (int i = 1; i < availableTagKeys_.size(); ++i) {
      if (availableTagKeys_.at(i).compare(selected, Qt::CaseInsensitive) == 0) {
        restore = i;
        break;
      }
    }
    tagBox_->setCurrentIndex(restore);
  }
  const QString key = availableTagKeys_.value(tagBox_->currentIndex());
  filterModel_->setTags(key.isEmpty() ? QStringList() : QStringList{key});
}

void ProblemsPanel::setKeyword(const QString& keyword) {
  searchEdit_->setText(keyword);
  filterModel_->setKeyword(keyword);
  updateEmptyState();
}

void ProblemsPanel::setDifficultyFilter(const QString& difficulty) {
  const QString d = difficulty.toLower();
  int index = 0;
  if (d == QLatin1String("easy"))
    index = 1;
  else if (d == QLatin1String("medium"))
    index = 2;
  else if (d == QLatin1String("hard"))
    index = 3;
  difficultyBox_->setCurrentIndex(index);
  onDifficultyIndex(index);
  updateEmptyState();
}

void ProblemsPanel::setTagFilter(const QString& tagKey) {
  int selected = 0;
  for (int i = 0; i < availableTagKeys_.size(); ++i) {
    if (availableTagKeys_.at(i).compare(tagKey, Qt::CaseInsensitive) == 0) {
      selected = i;
      break;
    }
  }
  tagBox_->setCurrentIndex(selected);
  const QString key = availableTagKeys_.value(selected);
  filterModel_->setTags(key.isEmpty() ? QStringList() : QStringList{key});
  updateEmptyState();
}

int ProblemsPanel::visibleCount() const {
  return filterModel_ ? filterModel_->rowCount() : 0;
}

void ProblemsPanel::refreshTheme() {
  if (listView_ && listView_->viewport()) listView_->viewport()->update();
}

void ProblemsPanel::showListProgress(int fetched, int total) {
  progressLabel_->setText(total < 0 ? tr("已拉取 %1…").arg(fetched)
                                    : tr("已拉取 %1 / %2").arg(fetched).arg(total));
  progressLabel_->show();
}

void ProblemsPanel::onDifficultyIndex(int index) {
  QString difficulty;
  switch (index) {
    case 1:
      difficulty = QStringLiteral("easy");
      break;
    case 2:
      difficulty = QStringLiteral("medium");
      break;
    case 3:
      difficulty = QStringLiteral("hard");
      break;
    default:
      break;
  }
  filterModel_->setDifficulty(difficulty);
  updateEmptyState();
}

}  // namespace alg
