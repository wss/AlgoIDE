#pragma once

#include <QDialog>

class QQuickWidget;

namespace alg {

class QmlTheme;
class SettingsBridge;
class SettingsService;

// 设置对话框（PRD FR-12 / TDD 6.11）：QML 表单 + SettingsBridge。
class SettingsDialog : public QDialog {
  Q_OBJECT

 public:
  explicit SettingsDialog(SettingsService* settings, QWidget* parent = nullptr);
  ~SettingsDialog() override;

 signals:
  void settingsSaved();
  void openLogsRequested();

 private:
  void setupQuickView();

  QQuickWidget* quickView_ = nullptr;
  SettingsBridge* settingsBridge_ = nullptr;
  QmlTheme* qmlTheme_ = nullptr;
};

}  // namespace alg
