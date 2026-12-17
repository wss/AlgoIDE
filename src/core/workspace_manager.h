#pragma once

#include <QString>
#include <QVector>

#include "common/problem.h"
#include "common/test_case.h"

namespace alg {

class SqliteStore;

// 工作区元数据（TDD 8.3 / 6.4.1）：每道题对应独立目录。
struct Workspace {
  QString problemId;   // frontendId（题号，展示/索引用）
  QString questionId;  // LeetCode 内部 questionId（提交接口 question_id，M3 起落 metadata）
  QString title;
  QString titleSlug;
  QString provider;  // leetcode-cn
  QString language;  // cpp
  QString mode;      // auto / manual
  QString path;      // workspace 根目录
  QString driverHash;  // 上次自动生成的 main.cpp 哈希（模板升级时判定可否重生成，TDD 6.4.2）
  int templateVersion = 1;

  bool isValid() const { return !titleSlug.isEmpty() && !path.isEmpty(); }
};

// 工作区管理（TDD 6.4.1 / 8.3 core/workspace_manager）：
// 创建/复用 workspace（solution.cpp / tests / build / metadata.json），
// 并维护 SQLite workspace 表。已存在时不覆盖用户代码。
class WorkspaceManager {
 public:
  WorkspaceManager(SqliteStore* store, QString workspaceRoot);

  QString workspaceRoot() const { return workspaceRoot_; }

  bool exists(const QString& titleSlug) const;
  Workspace createWorkspace(const ProblemDetail& detail);
  bool openWorkspace(const QString& titleSlug, Workspace* out) const;

  // Manual Mode 标记（TDD 6.4.5）：读 metadata.json mode，供 UI 顶部横幅展示；
  // 无 metadata 时返回空串（调用方按 auto 处理）。
  QString metadataMode(const QString& titleSlug) const;

  QString solutionPath(const Workspace& ws) const;
  QString testsDir(const Workspace& ws) const;
  QString buildDir(const Workspace& ws) const;
  bool writeMetadata(const Workspace& ws) const;

  // 自定义输入草稿按题保存在工作区根目录，原样保留 UTF-8 文本与尾随空白。
  QString loadCustomInput(const Workspace& ws) const;
  bool saveCustomInput(const Workspace& ws, const QString& text) const;

  // workspace 表主键（submission.workspace_id 字段用）；参数为 frontendId；无记录返回 -1。
  int workspaceDbId(const QString& problemId) const;

  // --- 用例管理（PRD 8.5 / TDD 8.2；tests/ 文件为权威存储，test_case 表为 UI 索引） ---
  // 读取全部用例（含禁用的；按文件名排序）。
  QVector<TestCase> loadCases(const Workspace& ws) const;
  // 分配下一个可用用例编号（如 case_002）。
  QString nextCaseFile(const Workspace& ws) const;
  // 保存（新建或覆盖）用例：写 .in / .out / .meta.json 并同步 test_case 表。
  bool saveCase(const Workspace& ws, const TestCase& c);
  bool deleteCase(const Workspace& ws, const QString& file);
  // 启用/停用：更新 meta.json 并改名 .in ↔ .in.disabled（驱动批量扫描只认 *.in）。
  bool setCaseEnabled(const Workspace& ws, const QString& file, bool enabled);

 private:
  QString slugDir(const QString& titleSlug) const;
  Workspace fromMetadata(const QString& dir) const;
  Workspace makeWorkspace(const ProblemDetail& detail, const QString& dir) const;
  bool upsertRow(const Workspace& ws) const;
  // 审计 E-F6：打开工作区时刷新 last_open_at
  void touchLastOpen(const Workspace& ws) const;
  static QString cppStarterCode(const ProblemDetail& detail);
  bool writeSampleCase(const Workspace& ws, const ProblemDetail& detail) const;
  // 选题驱动文件（TDD 6.4.2）：main.cpp 缺失时按签名生成（不覆盖用户手写），
  // lc_support.h / algoide_stl.h 缺失或落后时从随包资源刷新；mode 变化时回写 metadata。
  void prepareDriverFiles(const QString& dir, const ProblemDetail& detail, Workspace* ws) const;
  void syncCaseRow(const Workspace& ws, const TestCase& c) const;
  void deleteCaseRow(const Workspace& ws, const QString& file) const;

  SqliteStore* store_ = nullptr;
  QString workspaceRoot_;
};

}  // namespace alg
