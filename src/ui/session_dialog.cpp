#include "ui/session_dialog.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTextEdit>
#include <QVBoxLayout>

#include "ui/theme_palette.h"

namespace alg {

SessionDialog::SessionDialog(QWidget* parent) : QDialog(parent) {
  setWindowTitle(tr("登录 AlgoIDE"));
  setModal(true);
  resize(460, 320);

  auto* layout = new QVBoxLayout(this);
  auto* intro =
      new QLabel(tr("导入题库登录 Cookie 即可开始使用（仅本地保存，DPAPI 加密）。"), this);
  intro->setWordWrap(true);
  layout->addWidget(intro);

  auto* browserButton = new QPushButton(tr("打开浏览器导入（推荐）"), this);
  browserButton->setStyleSheet(QStringLiteral("QPushButton { background: %1; color: %2; "
                                              "padding: 6px 12px; font-weight: 600; }")
                                   .arg(theme::bg3().name(), theme::accent().name()));
  layout->addWidget(browserButton);

  auto* hint =
      new QLabel(tr("或手动粘贴 Cookie（浏览器 DevTools → Application → Cookies）："), this);
  hint->setStyleSheet(QStringLiteral("color: %1;").arg(theme::text1().name()));
  layout->addWidget(hint);

  cookieEdit_ = new QTextEdit(this);
  cookieEdit_->setPlaceholderText(tr("LEETCODE_SESSION=...; csrftoken=..."));
  cookieEdit_->setAcceptRichText(false);
  layout->addWidget(cookieEdit_, 1);

  auto* buttonRow = new QHBoxLayout;
  importButton_ = new QPushButton(tr("导入 Cookie"), this);
  auto* cancelButton = new QPushButton(tr("取消"), this);
  buttonRow->addWidget(importButton_);
  buttonRow->addWidget(cancelButton);
  buttonRow->addStretch(1);
  layout->addLayout(buttonRow);

  statusLabel_ = new QLabel(this);
  statusLabel_->setWordWrap(true);
  statusLabel_->setStyleSheet(QStringLiteral("color: %1;").arg(theme::hard().name()));
  layout->addWidget(statusLabel_);

  connect(browserButton, &QPushButton::clicked, this, [this]() { emit browserImportRequested(); });
  connect(importButton_, &QPushButton::clicked, this, [this]() {
    const QString raw = cookieEdit_->toPlainText().trimmed();
    if (!raw.isEmpty()) emit rawImportRequested(raw);
  });
  connect(cancelButton, &QPushButton::clicked, this, [this]() {
    emit cancelRequested();
    reject();
  });
}

void SessionDialog::onImportFinished(bool ok, const QString& error) {
  if (ok) {
    statusLabel_->setStyleSheet(QStringLiteral("color: %1;").arg(theme::easy().name()));
    statusLabel_->setText(tr("登录成功"));
    accept();
  } else {
    statusLabel_->setStyleSheet(QStringLiteral("color: %1;").arg(theme::hard().name()));
    statusLabel_->setText(tr("导入失败：%1").arg(error));
  }
}

}  // namespace alg
