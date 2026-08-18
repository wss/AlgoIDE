#include "ui/about_dialog.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QPushButton>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickWidget>
#include <QVBoxLayout>

#include "ui/about_model.h"
#include "ui/qml_theme.h"
#include "ui/qml_theme_apply.h"

namespace alg {

AboutDialog::AboutDialog(const QString& version, QWidget* parent, int initialTab)
    : QDialog(parent) {
  setWindowTitle(tr("关于 AlgoIDE"));
  setModal(true);
  resize(520, 420);
  setMinimumSize(400, 320);

  aboutModel_ = new AboutModel(version, this);
  aboutModel_->setCurrentTab(initialTab);
  qmlTheme_ = new QmlTheme(this);

  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 8);
  setupQuickView();
  layout->addWidget(quickView_, 1);

  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
  if (auto* closeBtn = buttons->button(QDialogButtonBox::Close)) closeBtn->setText(tr("关闭"));
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  layout->addWidget(buttons);
}

void AboutDialog::setupQuickView() {
  quickView_ = new QQuickWidget(this);
  quickView_->setObjectName(QStringLiteral("aboutQuick"));
  quickView_->setResizeMode(QQuickWidget::SizeRootObjectToView);
  quickView_->setClearColor(qmlTheme_->bg1());
  quickView_->setAttribute(Qt::WA_AlwaysStackOnTop, false);
  quickView_->setFocusPolicy(Qt::ClickFocus);

  QQmlEngine::setObjectOwnership(aboutModel_, QQmlEngine::CppOwnership);
  QQmlEngine::setObjectOwnership(qmlTheme_, QQmlEngine::CppOwnership);

  QQmlContext* ctx = quickView_->rootContext();
  ctx->setContextProperty(QStringLiteral("aboutModel"), aboutModel_);
  ctx->setContextProperty(QStringLiteral("theme"), qmlTheme_);

  quickView_->setSource(QUrl(QStringLiteral("qrc:/qt/qml/AlgoIDE/qml/About.qml")));
  if (quickView_->status() == QQuickWidget::Error) {
    const auto errs = quickView_->errors();
    QString msg = QStringLiteral("About.qml load failed");
    for (const auto& e : errs) msg += QLatin1Char('\n') + e.toString();
    auto* fallback = new QLabel(msg, quickView_);
    fallback->setWordWrap(true);
    fallback->setStyleSheet(QStringLiteral("color:#f85149; padding:8px;"));
  }
  applyQmlThemeToQuickWidget(quickView_, qmlTheme_);
}

AboutDialog::~AboutDialog() {
  if (quickView_) {
    quickView_->setSource(QUrl());
    quickView_ = nullptr;
  }
}

}  // namespace alg
