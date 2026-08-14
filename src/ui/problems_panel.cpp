#include "ui/problems_panel.h"

#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QPushButton>
#include <QShortcut>
#include <QVBoxLayout>

#include "ui/problem_filter_model.h"
#include "ui/problem_item_delegate.h"
#include "ui/problem_list_model.h"

namespace alg {

namespace {
const char* kAllDifficulty = "全部难度";
}

ProblemsPanel::ProblemsPanel(QWidget* parent) : QWidget(parent) {
  setObjectName("sidePanel");

  auto* title = new QLabel(tr("PROBLEMS"), this);
  title->setObjectName("panelTitle");

  auto* titleRow = new QHBoxLayout;
  titleRow->setContentsMargins(0, 0, 0, 0);
  titleRow->addWidget(title);
  titleRow->addStretch(1);
  refreshButton_ = new QPushButton(tr("刷新"), this);
  refreshButton_->setFlat(true);
  refreshButton_->setToolTip(tr("重新拉取题目列表（离线时仍可用本地缓存）"));
  titleRow->addWidget(refreshButton_);

  searchEdit_ = new QLineEdit(this);
  searchEdit_->setPlaceholderText(tr("搜索题号 / 标题"));
  searchEdit_->setClearButtonEnabled(true);
  // Esc 清空搜索（交互细节，M4）
  auto* clearShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), searchEdit_);
  clearShortcut->setContext(Qt::WidgetShortcut);
  connect(clearShortcut, &QShortcut::activated, searchEdit_, &QLineEdit::clear);

  difficultyBox_ = new QComboBox(this);
  difficultyBox_->addItem(tr("全部难度"));
  difficultyBox_->addItem(tr("Easy"));
  difficultyBox_->addItem(tr("Medium"));
  difficultyBox_->addItem(tr("Hard"));

  auto* filterRow = new QHBoxLayout;
  filterRow->setContentsMargins(0, 0, 0, 0);
  filterRow->addWidget(searchEdit_, 1);
  filterRow->addWidget(difficultyBox_);

  listModel_ = new ProblemListModel(this);
  filterModel_ = new ProblemFilterModel(this);
  filterModel_->setSourceModel(listModel_);

  listView_ = new QListView(this);
  listView_->setObjectName("problemList");
  listView_->setModel(filterModel_);
  listView_->setItemDelegate(new ProblemItemDelegate(listView_));
  listView_->setEditTriggers(QAbstractItemView::NoEditTriggers);
  listView_->setSelectionMode(QAbstractItemView::SingleSelection);
  listView_->setUniformItemSizes(true);
  listView_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
  listView_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(10, 8, 10, 0);  // 左右留白，标题/筛选行不贴边
  layout->addLayout(titleRow);
  layout->addLayout(filterRow);
  layout->addWidget(listView_, 1);

  connect(searchEdit_, &QLineEdit::textChanged, filterModel_, &ProblemFilterModel::setKeyword);
  connect(difficultyBox_, &QComboBox::currentIndexChanged, this,
          &ProblemsPanel::onDifficultyChanged);
  connect(refreshButton_, &QPushButton::clicked, this,
          [this]() { emit refreshRequested(); });
  connect(listView_, &QListView::clicked, this, [this](const QModelIndex& index) {
    const QString slug = filterModel_->data(index, ProblemListModel::TitleSlugRole).toString();
    if (!slug.isEmpty()) emit problemSelected(slug);
  });
}

void ProblemsPanel::setProblems(QVector<Problem> problems) {
  listModel_->setProblems(std::move(problems));
}

void ProblemsPanel::setKeyword(const QString& keyword) {
  searchEdit_->setText(keyword);
}

void ProblemsPanel::setDifficultyFilter(const QString& difficulty) {
  int idx = 0;  // 全部难度
  const QString d = difficulty.toLower();
  if (d == "easy")
    idx = 1;
  else if (d == "medium")
    idx = 2;
  else if (d == "hard")
    idx = 3;
  difficultyBox_->setCurrentIndex(idx);
}

int ProblemsPanel::visibleCount() const {
  return filterModel_->rowCount();
}

void ProblemsPanel::onDifficultyChanged(int index) {
  switch (index) {
    case 1:
      filterModel_->setDifficulty("easy");
      break;
    case 2:
      filterModel_->setDifficulty("medium");
      break;
    case 3:
      filterModel_->setDifficulty("hard");
      break;
    default:
      filterModel_->setDifficulty("");
      break;
  }
}

}  // namespace alg
