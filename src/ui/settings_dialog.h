#pragma once

#include <QColor>
#include <QDialog>

class QCheckBox;
class QSpinBox;
class QRadioButton;
class QPushButton;

// 设置对话框（PRD FR-12 / TDD 6.11）：编辑 SettingsService 持久化设置。
// 值在「确定」时写入；之后 emit settingsSaved() 由组合根重载生效
// （自动保存间隔 / 运行与编译超时 / 判题轮询 / 列表缓存新鲜度 / 主题 / 字体）。

namespace alg {

class SettingsService;

class SettingsDialog : public QDialog {
  Q_OBJECT

 public:
  explicit SettingsDialog(SettingsService* settings, QWidget* parent = nullptr);

 signals:
  void settingsSaved();
  void openLogsRequested();

 private:
  void loadFromSettings();
  void saveToSettings();

  SettingsService* settings_ = nullptr;
  QSpinBox* autosaveSpin_ = nullptr;
  QSpinBox* runTimeoutSpin_ = nullptr;
  QSpinBox* compileTimeoutSpin_ = nullptr;
  QSpinBox* judgeFastSpin_ = nullptr;
  QSpinBox* judgeIntervalSpin_ = nullptr;
  QSpinBox* judgeRetriesSpin_ = nullptr;
  QSpinBox* freshnessSpin_ = nullptr;
  QRadioButton* darkRadio_ = nullptr;
  QRadioButton* lightRadio_ = nullptr;
  QSpinBox* ideFontSpin_ = nullptr;
  QSpinBox* editorFontSpin_ = nullptr;
  QCheckBox* editorFgFollowTheme_ = nullptr;
  QPushButton* editorFgButton_ = nullptr;
  QColor editorFgColor_;
};

}  // namespace alg
