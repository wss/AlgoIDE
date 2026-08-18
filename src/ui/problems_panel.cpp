#include "ui/problems_panel.h"

#include <QLabel>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickWidget>
#include <QVBoxLayout>

#include "ui/problem_filter_model.h"
#include "ui/problem_list_bridge.h"
#include "ui/problem_list_model.h"
#include "ui/qml_theme.h"
#include "ui/qml_theme_apply.h"

namespace alg {

ProblemsPanel::ProblemsPanel(QWidget* parent) : QWidget(parent) {
  setObjectName("sidePanel");

  listModel_ = new ProblemListModel(this);
  filterModel_ = new ProblemFilterModel(this);
  filterModel_->setSourceModel(listModel_);
  listBridge_ = new ProblemListBridge(this);
  qmlTheme_ = new QmlTheme(this);

  setupQuickList();

  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->addWidget(quickList_, 1);

  connect(listBridge_, &ProblemListBridge::problemSelected, this, &ProblemsPanel::problemSelected);
  connect(listBridge_, &ProblemListBridge::refreshRequested, this, &ProblemsPanel::refreshRequested);
  connect(listBridge_, &ProblemListBridge::keywordEdited, filterModel_,
          &ProblemFilterModel::setKeyword);
  connect(listBridge_, &ProblemListBridge::difficultyEdited, this,
          &ProblemsPanel::onDifficultyIndex);
}

void ProblemsPanel::setupQuickList() {
  quickList_ = new QQuickWidget(this);
  quickList_->setObjectName(QStringLiteral("problemListQuick"));
  quickList_->setResizeMode(QQuickWidget::SizeRootObjectToView);
  quickList_->setClearColor(qmlTheme_->bg1());
  quickList_->setAttribute(Qt::WA_AlwaysStackOnTop, false);

  QQmlEngine::setObjectOwnership(filterModel_, QQmlEngine::CppOwnership);
  QQmlEngine::setObjectOwnership(listBridge_, QQmlEngine::CppOwnership);
  QQmlEngine::setObjectOwnership(qmlTheme_, QQmlEngine::CppOwnership);

  QQmlContext* ctx = quickList_->rootContext();
  ctx->setContextProperty(QStringLiteral("problemModel"), filterModel_);
  ctx->setContextProperty(QStringLiteral("problemBridge"), listBridge_);
  ctx->setContextProperty(QStringLiteral("theme"), qmlTheme_);

  quickList_->setSource(QUrl(QStringLiteral("qrc:/qt/qml/AlgoIDE/qml/ProblemList.qml")));
  if (quickList_->status() == QQuickWidget::Error) {
    const auto errs = quickList_->errors();
    QString msg = QStringLiteral("ProblemList.qml load failed");
    for (const auto& e : errs) msg += QLatin1Char('\n') + e.toString();
    auto* fallback = new QLabel(msg, quickList_);
    fallback->setWordWrap(true);
    fallback->setStyleSheet(QStringLiteral("color:#f85149; padding:8px;"));
  }
  applyQmlThemeToQuickWidget(quickList_, qmlTheme_);
}

ProblemsPanel::~ProblemsPanel() {
  if (quickList_) {
    quickList_->setSource(QUrl());
    quickList_ = nullptr;
  }
}

void ProblemsPanel::setProblems(QVector<Problem> problems) {
  listModel_->setProblems(std::move(problems));
  listBridge_->setProgress({}, false);
}

void ProblemsPanel::setKeyword(const QString& keyword) {
  listBridge_->setKeyword(keyword);
  filterModel_->setKeyword(keyword);
}

void ProblemsPanel::setDifficultyFilter(const QString& difficulty) {
  const QString d = difficulty.toLower();
  int idx = 0;
  if (d == QLatin1String("easy")) idx = 1;
  else if (d == QLatin1String("medium")) idx = 2;
  else if (d == QLatin1String("hard")) idx = 3;
  listBridge_->setDifficultyIndex(idx);
  onDifficultyIndex(idx);
}

int ProblemsPanel::visibleCount() const {
  return filterModel_ ? filterModel_->rowCount() : 0;
}

void ProblemsPanel::refreshTheme() {
  applyQmlThemeToQuickWidget(quickList_, qmlTheme_);
}

void ProblemsPanel::showListProgress(int fetched, int total) {
  QString text;
  if (total < 0)
    text = tr("已拉取 %1…").arg(fetched);
  else
    text = tr("已拉取 %1 / %2").arg(fetched).arg(total);
  listBridge_->setProgress(text, true);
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
}

}  // namespace alg
