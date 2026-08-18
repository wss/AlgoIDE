#include "ui/problem_detail_panel.h"

#include <QLabel>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickWidget>
#include <QVBoxLayout>

#include "ui/problem_detail_model.h"
#include "ui/qml_theme.h"
#include "ui/qml_theme_apply.h"

namespace alg {

ProblemDetailPanel::ProblemDetailPanel(QWidget* parent) : QWidget(parent) {
  setObjectName("detailPanel");

  detailModel_ = new ProblemDetailModel(this);
  qmlTheme_ = new QmlTheme(this);
  setupQuickView();

  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->addWidget(quickView_, 1);

  showEmpty();
}

void ProblemDetailPanel::setupQuickView() {
  quickView_ = new QQuickWidget(this);
  quickView_->setObjectName(QStringLiteral("problemDetailQuick"));
  quickView_->setResizeMode(QQuickWidget::SizeRootObjectToView);
  quickView_->setClearColor(qmlTheme_->bg1());
  quickView_->setAttribute(Qt::WA_AlwaysStackOnTop, false);

  QQmlEngine::setObjectOwnership(detailModel_, QQmlEngine::CppOwnership);
  QQmlEngine::setObjectOwnership(qmlTheme_, QQmlEngine::CppOwnership);

  QQmlContext* ctx = quickView_->rootContext();
  ctx->setContextProperty(QStringLiteral("detailModel"), detailModel_);
  ctx->setContextProperty(QStringLiteral("theme"), qmlTheme_);

  quickView_->setSource(QUrl(QStringLiteral("qrc:/qt/qml/AlgoIDE/qml/ProblemDetail.qml")));
  if (quickView_->status() == QQuickWidget::Error) {
    const auto errs = quickView_->errors();
    QString msg = QStringLiteral("ProblemDetail.qml load failed");
    for (const auto& e : errs) msg += QLatin1Char('\n') + e.toString();
    auto* fallback = new QLabel(msg, quickView_);
    fallback->setWordWrap(true);
    fallback->setStyleSheet(QStringLiteral("color:#f85149; padding:8px;"));
  }
  applyQmlThemeToQuickWidget(quickView_, qmlTheme_);
}

void ProblemDetailPanel::showDetail(const ProblemDetail& detail) {
  detailModel_->setDetail(detail);
}

void ProblemDetailPanel::showEmpty() {
  detailModel_->clear();
}

void ProblemDetailPanel::refreshTheme() {
  applyQmlThemeToQuickWidget(quickView_, qmlTheme_);
  if (detailModel_) detailModel_->refreshTheme();
}

ProblemDetailPanel::~ProblemDetailPanel() {
  if (quickView_) {
    quickView_->setSource(QUrl());
    quickView_ = nullptr;
  }
}

}  // namespace alg
