#pragma once

#include <QObject>
#include <QString>

// 用户设置服务（TDD 6.11 / PRD FR-12）：settings 表 KV 持久化（SqliteStore），
// 全部设置带默认值，类型化访问；写值后 emit changed 供重载生效。
// 审计修复 H6/F10：此前自动保存间隔、运行超时、判题轮询、缓存新鲜度均硬编码，
// 现统一收敛到本服务，由设置对话框（ui/settings_dialog）编辑。

namespace alg {

class SqliteStore;

class SettingsService : public QObject {
  Q_OBJECT

 public:
  explicit SettingsService(SqliteStore* store, QObject* parent = nullptr);

  // 可用性：store 未打开时全部读默认值、写无效（isOpen=false）。
  bool isOpen() const { return store_ != nullptr; }

  // 自动保存间隔（秒，PRD 8.2：默认 60 = 1 分钟）
  int autosaveIntervalSec() const;
  void setAutosaveIntervalSec(int sec);

  // 本地运行超时（毫秒，PRD 8.4；默认 15000，与 ProcessRequest 基线一致）
  int runTimeoutMs() const;
  void setRunTimeoutMs(int ms);

  // 编译超时（毫秒，PRD 8.3；默认 30000）
  int compileTimeoutMs() const;
  void setCompileTimeoutMs(int ms);

  // 判题轮询（PRD 8.6 V1.2：首轮约 2s 快轮询 + 60s×5 兜底，TDD 6.9）
  int judgeFastPollMs() const;      // 首轮快轮询间隔，默认 2000
  int judgePollIntervalMs() const;  // 慢轮询间隔，默认 60000
  int judgeMaxRetries() const;      // 慢轮询次数，默认 5
  void setJudgePoll(int fastMs, int intervalMs, int retries);

  // 题目列表缓存新鲜度（小时，TDD 6.3；默认 24）
  int listFreshnessHours() const;
  void setListFreshnessHours(int hours);

  // 主题："dark"（默认）/ "light"（视图菜单切换时持久化）
  QString themeMode() const;
  void setThemeMode(const QString& mode);

  // 主窗口布局（版本化 JSON + Base64；空串 = 使用默认布局）
  QString uiLayoutState() const;
  void setUiLayoutState(const QString& state);

  // IDE 默认字号（pt，8~16，默认 10）；不含编辑器等宽字体
  int ideFontPointSize() const;
  void setIdeFontPointSize(int pointSize);

  // 编辑器等宽字号（pt，10~24，默认 12）
  int editorFontPointSize() const;
  void setEditorFontPointSize(int pointSize);

  // 编辑器正文色（#RRGGBB）；空串表示跟随主题
  QString editorFgColor() const;
  void setEditorFgColor(const QString& hex);

 signals:
  // 设置变化（UI 保存后发出；应用层按需重载）
  void changed();

 private:
  QString get(const QString& key, const QString& fallback) const;
  void put(const QString& key, const QString& value);

  SqliteStore* store_ = nullptr;
};

}  // namespace alg
