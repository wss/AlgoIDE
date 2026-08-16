#include "ui/problems_panel.h"

#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QPushButton>
#include <QRegularExpression>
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

  auto* title = new QLabel(tr("题库"), this);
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
  difficultyBox_->addItem(tr("简单"));
  difficultyBox_->addItem(tr("中等"));
  difficultyBox_->addItem(tr("困难"));

  // 标签筛选（PRD 8.1 / 审计 M15）：逗号/空格分隔多个标签，需全部命中
  tagEdit_ = new QLineEdit(this);
  tagEdit_->setPlaceholderText(tr("标签筛选（逗号分隔，如 数组,哈希表）"));
  tagEdit_->setClearButtonEnabled(true);

  auto* filterRow = new QHBoxLayout;
  filterRow->setContentsMargins(0, 0, 0, 0);
  filterRow->addWidget(searchEdit_, 1);
  filterRow->addWidget(difficultyBox_);

  // M8：拉取进度提示（搜索行旁，默认隐藏；listReady 后由 setProblems 隐藏）。
  progressLabel_ = new QLabel(this);
  progressLabel_->setObjectName(QStringLiteral("listProgress"));
  progressLabel_->hide();
  filterRow->addWidget(progressLabel_);

  auto* tagRow = new QHBoxLayout;
  tagRow->setContentsMargins(0, 0, 0, 0);
  tagRow->addWidget(tagEdit_, 1);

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
  layout->addLayout(tagRow);
  layout->addWidget(listView_, 1);

  connect(searchEdit_, &QLineEdit::textChanged, filterModel_, &ProblemFilterModel::setKeyword);
  connect(difficultyBox_, &QComboBox::currentIndexChanged, this,
          &ProblemsPanel::onDifficultyChanged);
  connect(refreshButton_, &QPushButton::clicked, this,
          [this]() { emit refreshRequested(true); });  // 手动刷新强制重拉（H3）
  // 标签筛选：输入按逗号/空格切分（中文逗号兼容），空列表 = 不过滤
  connect(tagEdit_, &QLineEdit::textChanged, this, [this](const QString& text) {
    QStringList tags;
    const QStringList parts = text.split(QRegularExpression(QStringLiteral("[,，\\s]+")),
                                         Qt::SkipEmptyParts);
    for (const QString& part : parts) {
      const QString tag = part.trimmed();
      if (!tag.isEmpty()) tags << tag;
    }
    filterModel_->setTags(tags);
  });
  connect(listView_, &QListView::clicked, this, [this](const QModelIndex& index) {
    const QString slug = filterModel_->data(index, ProblemListModel::TitleSlugRole).toString();
    if (!slug.isEmpty()) emit problemSelected(slug);
  });
}

void ProblemsPanel::setProblems(QVector<Problem> problems) {
  listModel_->setProblems(std::move(problems));
  progressLabel_->hide();  // listReady 后隐藏拉取进度（M8）
}

void ProblemsPanel::showListProgress(int fetched, int total) {
  progressLabel_->setText(total < 0
                              ? tr("正在拉取题库… %1").arg(fetched)
                              : tr("正在拉取题库… %1/%2").arg(fetched).arg(total));
  progressLabel_->show();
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
