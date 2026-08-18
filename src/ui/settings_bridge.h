#pragma once

#include <QColor>
#include <QObject>
#include <QString>

namespace alg {

class SettingsService;

// 设置对话框 ↔ QML：加载/保存 SettingsService；颜色选择由 C++ 弹 QColorDialog。
class SettingsBridge : public QObject {
  Q_OBJECT
  Q_PROPERTY(int autosaveSec READ autosaveSec WRITE setAutosaveSec NOTIFY changed)
  Q_PROPERTY(int runTimeoutSec READ runTimeoutSec WRITE setRunTimeoutSec NOTIFY changed)
  Q_PROPERTY(int compileTimeoutSec READ compileTimeoutSec WRITE setCompileTimeoutSec NOTIFY changed)
  Q_PROPERTY(int judgeFastSec READ judgeFastSec WRITE setJudgeFastSec NOTIFY changed)
  Q_PROPERTY(int judgeIntervalSec READ judgeIntervalSec WRITE setJudgeIntervalSec NOTIFY changed)
  Q_PROPERTY(int judgeRetries READ judgeRetries WRITE setJudgeRetries NOTIFY changed)
  Q_PROPERTY(int freshnessHours READ freshnessHours WRITE setFreshnessHours NOTIFY changed)
  Q_PROPERTY(bool darkTheme READ darkTheme WRITE setDarkTheme NOTIFY changed)
  Q_PROPERTY(int ideFontPt READ ideFontPt WRITE setIdeFontPt NOTIFY changed)
  Q_PROPERTY(int editorFontPt READ editorFontPt WRITE setEditorFontPt NOTIFY changed)
  Q_PROPERTY(bool editorFgFollow READ editorFgFollow WRITE setEditorFgFollow NOTIFY changed)
  Q_PROPERTY(QString editorFgName READ editorFgName NOTIFY changed)

 public:
  explicit SettingsBridge(SettingsService* settings, QObject* parent = nullptr);

  void loadFromSettings();
  void saveToSettings();

  int autosaveSec() const { return autosaveSec_; }
  void setAutosaveSec(int v) {
    if (autosaveSec_ == v) return;
    autosaveSec_ = v;
    emit changed();
  }
  int runTimeoutSec() const { return runTimeoutSec_; }
  void setRunTimeoutSec(int v) {
    if (runTimeoutSec_ == v) return;
    runTimeoutSec_ = v;
    emit changed();
  }
  int compileTimeoutSec() const { return compileTimeoutSec_; }
  void setCompileTimeoutSec(int v) {
    if (compileTimeoutSec_ == v) return;
    compileTimeoutSec_ = v;
    emit changed();
  }
  int judgeFastSec() const { return judgeFastSec_; }
  void setJudgeFastSec(int v) {
    if (judgeFastSec_ == v) return;
    judgeFastSec_ = v;
    emit changed();
  }
  int judgeIntervalSec() const { return judgeIntervalSec_; }
  void setJudgeIntervalSec(int v) {
    if (judgeIntervalSec_ == v) return;
    judgeIntervalSec_ = v;
    emit changed();
  }
  int judgeRetries() const { return judgeRetries_; }
  void setJudgeRetries(int v) {
    if (judgeRetries_ == v) return;
    judgeRetries_ = v;
    emit changed();
  }
  int freshnessHours() const { return freshnessHours_; }
  void setFreshnessHours(int v) {
    if (freshnessHours_ == v) return;
    freshnessHours_ = v;
    emit changed();
  }
  bool darkTheme() const { return darkTheme_; }
  void setDarkTheme(bool v) {
    if (darkTheme_ == v) return;
    darkTheme_ = v;
    emit changed();
  }
  int ideFontPt() const { return ideFontPt_; }
  void setIdeFontPt(int v) {
    if (ideFontPt_ == v) return;
    ideFontPt_ = v;
    emit changed();
  }
  int editorFontPt() const { return editorFontPt_; }
  void setEditorFontPt(int v) {
    if (editorFontPt_ == v) return;
    editorFontPt_ = v;
    emit changed();
  }
  bool editorFgFollow() const { return editorFgFollow_; }
  void setEditorFgFollow(bool v);
  QString editorFgName() const { return editorFgName_; }

  Q_INVOKABLE void pickEditorFg();
  Q_INVOKABLE void accept();
  Q_INVOKABLE void reject();
  Q_INVOKABLE void openLogs();

 signals:
  void changed();
  void accepted();
  void rejected();
  void openLogsRequested();

 private:
  SettingsService* settings_ = nullptr;
  int autosaveSec_ = 60;
  int runTimeoutSec_ = 15;
  int compileTimeoutSec_ = 30;
  int judgeFastSec_ = 2;
  int judgeIntervalSec_ = 60;
  int judgeRetries_ = 5;
  int freshnessHours_ = 24;
  bool darkTheme_ = true;
  int ideFontPt_ = 10;
  int editorFontPt_ = 12;
  bool editorFgFollow_ = true;
  QColor editorFgColor_;
  QString editorFgName_;
};

}  // namespace alg
