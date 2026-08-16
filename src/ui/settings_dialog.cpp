#include "ui/settings_dialog.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include "core/settings_service.h"
#include "ui/theme_palette.h"

namespace alg {

SettingsDialog::SettingsDialog(SettingsService* settings, QWidget* parent)
    : QDialog(parent), settings_(settings) {
  setWindowTitle(tr("设置"));
  setMinimumWidth(400);

  auto* form = new QFormLayout;
  autosaveSpin_ = new QSpinBox(this);
  autosaveSpin_->setRange(30, 600);
  autosaveSpin_->setSuffix(tr(" 秒"));
  form->addRow(tr("自动保存间隔"), autosaveSpin_);

  runTimeoutSpin_ = new QSpinBox(this);
  runTimeoutSpin_->setRange(1, 120);
  runTimeoutSpin_->setSuffix(tr(" 秒"));
  form->addRow(tr("本地运行超时"), runTimeoutSpin_);

  compileTimeoutSpin_ = new QSpinBox(this);
  compileTimeoutSpin_->setRange(5, 120);
  compileTimeoutSpin_->setSuffix(tr(" 秒"));
  form->addRow(tr("编译超时"), compileTimeoutSpin_);

  judgeFastSpin_ = new QSpinBox(this);
  judgeFastSpin_->setRange(1, 30);
  judgeFastSpin_->setSuffix(tr(" 秒"));
  form->addRow(tr("判题首轮轮询"), judgeFastSpin_);

  judgeIntervalSpin_ = new QSpinBox(this);
  judgeIntervalSpin_->setRange(10, 300);
  judgeIntervalSpin_->setSuffix(tr(" 秒"));
  form->addRow(tr("判题慢轮询间隔"), judgeIntervalSpin_);

  judgeRetriesSpin_ = new QSpinBox(this);
  judgeRetriesSpin_->setRange(1, 10);
  judgeRetriesSpin_->setSuffix(tr(" 次"));
  form->addRow(tr("判题兜底轮询次数"), judgeRetriesSpin_);

  freshnessSpin_ = new QSpinBox(this);
  freshnessSpin_->setRange(1, 168);
  freshnessSpin_->setSuffix(tr(" 小时"));
  form->addRow(tr("题库缓存新鲜度"), freshnessSpin_);

  auto* themeRow = new QWidget(this);
  auto* themeLayout = new QHBoxLayout(themeRow);
  themeLayout->setContentsMargins(0, 0, 0, 0);
  darkRadio_ = new QRadioButton(tr("深色（默认）"), themeRow);
  lightRadio_ = new QRadioButton(tr("浅色"), themeRow);
  themeLayout->addWidget(darkRadio_);
  themeLayout->addWidget(lightRadio_);
  themeLayout->addStretch();
  form->addRow(tr("主题"), themeRow);

  ideFontSpin_ = new QSpinBox(this);
  ideFontSpin_->setRange(8, 16);
  ideFontSpin_->setSuffix(tr(" pt"));
  form->addRow(tr("界面字体大小"), ideFontSpin_);

  editorFontSpin_ = new QSpinBox(this);
  editorFontSpin_->setRange(10, 24);
  editorFontSpin_->setSuffix(tr(" pt"));
  form->addRow(tr("编辑器字体大小"), editorFontSpin_);

  auto* colorRow = new QWidget(this);
  auto* colorLayout = new QHBoxLayout(colorRow);
  colorLayout->setContentsMargins(0, 0, 0, 0);
  editorFgFollowTheme_ = new QCheckBox(tr("跟随主题"), colorRow);
  editorFgButton_ = new QPushButton(tr("选择颜色…"), colorRow);
  colorLayout->addWidget(editorFgFollowTheme_);
  colorLayout->addWidget(editorFgButton_);
  colorLayout->addStretch();
  form->addRow(tr("编辑器正文颜色"), colorRow);
  connect(editorFgFollowTheme_, &QCheckBox::toggled, this, [this](bool follow) {
    editorFgButton_->setEnabled(!follow);
  });
  connect(editorFgButton_, &QPushButton::clicked, this, [this]() {
    const QColor picked = QColorDialog::getColor(editorFgColor_.isValid() ? editorFgColor_
                                                                          : theme::text0(),
                                                 this, tr("编辑器正文颜色"));
    if (!picked.isValid()) return;
    editorFgColor_ = picked;
    editorFgButton_->setText(picked.name());
  });

  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
  if (auto* ok = buttons->button(QDialogButtonBox::Ok)) ok->setText(tr("确定"));
  if (auto* cancel = buttons->button(QDialogButtonBox::Cancel)) cancel->setText(tr("取消"));
  auto* openLogs = buttons->addButton(tr("打开日志目录"), QDialogButtonBox::ActionRole);
  connect(openLogs, &QPushButton::clicked, this, &SettingsDialog::openLogsRequested);
  connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
    saveToSettings();
    emit settingsSaved();
    accept();
  });
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

  auto* layout = new QVBoxLayout(this);
  layout->addLayout(form);
  layout->addWidget(buttons);

  loadFromSettings();
}

void SettingsDialog::loadFromSettings() {
  autosaveSpin_->setValue(settings_->autosaveIntervalSec());
  runTimeoutSpin_->setValue(settings_->runTimeoutMs() / 1000);
  compileTimeoutSpin_->setValue(settings_->compileTimeoutMs() / 1000);
  judgeFastSpin_->setValue(settings_->judgeFastPollMs() / 1000);
  judgeIntervalSpin_->setValue(settings_->judgePollIntervalMs() / 1000);
  judgeRetriesSpin_->setValue(settings_->judgeMaxRetries());
  freshnessSpin_->setValue(settings_->listFreshnessHours());
  const bool dark = settings_->themeMode() != QLatin1String("light");
  darkRadio_->setChecked(dark);
  lightRadio_->setChecked(!dark);
  ideFontSpin_->setValue(settings_->ideFontPointSize());
  editorFontSpin_->setValue(settings_->editorFontPointSize());
  const QString fg = settings_->editorFgColor();
  const bool follow = fg.isEmpty();
  editorFgFollowTheme_->setChecked(follow);
  editorFgButton_->setEnabled(!follow);
  editorFgColor_ = follow ? QColor() : QColor(fg);
  editorFgButton_->setText(follow ? tr("选择颜色…") : editorFgColor_.name());
}

void SettingsDialog::saveToSettings() {
  settings_->setAutosaveIntervalSec(autosaveSpin_->value());
  settings_->setRunTimeoutMs(runTimeoutSpin_->value() * 1000);
  settings_->setCompileTimeoutMs(compileTimeoutSpin_->value() * 1000);
  settings_->setJudgePoll(judgeFastSpin_->value() * 1000, judgeIntervalSpin_->value() * 1000,
                          judgeRetriesSpin_->value());
  settings_->setListFreshnessHours(freshnessSpin_->value());
  settings_->setThemeMode(lightRadio_->isChecked() ? QStringLiteral("light")
                                                   : QStringLiteral("dark"));
  settings_->setIdeFontPointSize(ideFontSpin_->value());
  settings_->setEditorFontPointSize(editorFontSpin_->value());
  if (editorFgFollowTheme_->isChecked())
    settings_->setEditorFgColor(QString());
  else
    settings_->setEditorFgColor(editorFgColor_.isValid() ? editorFgColor_.name() : QString());
}

}  // namespace alg
