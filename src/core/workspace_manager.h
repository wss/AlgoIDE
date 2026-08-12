#pragma once

#include <QString>

#include "common/problem.h"

namespace alg {

class SqliteStore;

// 工作区元数据（TDD 8.3 / 6.4.1）：每道题对应独立目录。
struct Workspace {
  QString problemId;
  QString title;
  QString titleSlug;
  QString provider;  // leetcode-cn
  QString language;  // cpp
  QString mode;      // auto / manual
  QString path;      // workspace 根目录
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

  QString solutionPath(const Workspace& ws) const;
  QString testsDir(const Workspace& ws) const;
  QString buildDir(const Workspace& ws) const;
  bool writeMetadata(const Workspace& ws) const;

 private:
  QString slugDir(const QString& titleSlug) const;
  Workspace fromMetadata(const QString& dir) const;
  Workspace makeWorkspace(const ProblemDetail& detail, const QString& dir) const;
  bool upsertRow(const Workspace& ws) const;
  static QString cppStarterCode(const ProblemDetail& detail);
  bool writeSampleCase(const Workspace& ws, const ProblemDetail& detail) const;

  SqliteStore* store_ = nullptr;
  QString workspaceRoot_;
};

}  // namespace alg
