#include "ui/problem_detail_panel.h"

#include <QClipboard>
#include <QDesktopServices>
#include <QGuiApplication>
#include <QLabel>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickWidget>
#include <QUrl>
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
  ctx->setContextProperty(QStringLiteral("detailActions"), this);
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

bool ProblemDetailPanel::isSafeExternalLink(const QString& link) {
  const QUrl url(link.trimmed());
  return url.isValid() && !url.host().isEmpty() &&
         (url.scheme().compare(QStringLiteral("https"), Qt::CaseInsensitive) == 0 ||
          url.scheme().compare(QStringLiteral("http"), Qt::CaseInsensitive) == 0);
}

void ProblemDetailPanel::openExternalLink(const QString& link) {
  if (!isSafeExternalLink(link)) return;
  QDesktopServices::openUrl(QUrl(link.trimmed()));
}

void ProblemDetailPanel::copyExampleInput(int index) {
  const alg::ProblemExample example = detailModel_->exampleAt(index);
  if (example.input.trimmed().isEmpty()) return;
  QGuiApplication::clipboard()->setText(example.input);
}

void ProblemDetailPanel::fillExampleInput(int index) {
  if (detailModel_->exampleAt(index).input.trimmed().isEmpty()) return;
  emit exampleFillRequested(index);
}

void ProblemDetailPanel::addExampleCase(int index) {
  const alg::ProblemExample example = detailModel_->exampleAt(index);
  if (example.input.trimmed().isEmpty()) return;
  emit exampleCaseRequested(example);
}

ProblemDetailPanel::~ProblemDetailPanel() {
  if (quickView_) {
    quickView_->setSource(QUrl());
    quickView_ = nullptr;
  }
}

}  // namespace alg
