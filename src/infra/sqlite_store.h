#pragma once

#include <QString>

class QSqlDatabase;

namespace alg {

// SQLite 存储封装（TDD 8.2）：打开/建库、建表/迁移、连接管理。
// 数据库文件默认位于 %APPDATA%/AlgoIDE/algoide.db（TDD 8.2）。
class SqliteStore {
 public:
  SqliteStore() = default;
  ~SqliteStore();

  SqliteStore(const SqliteStore&) = delete;
  SqliteStore& operator=(const SqliteStore&) = delete;

  // 打开（不存在则创建）并执行建表迁移；失败返回 false。
  bool open(const QString& path);
  bool isOpen() const { return open_; }
  QString path() const { return path_; }

  // 默认数据库路径：%APPDATA%/AlgoIDE/algoide.db。
  static QString defaultPath();

  // 供上层模块使用的连接对象（ProblemCache / SessionManager）。
  QSqlDatabase database() const;

  // 直接执行单条 SQL（建表/迁移/测试辅助），失败返回 false 并记日志。
  bool exec(const QString& sql);

 private:
  bool migrate();

  QString path_;
  QString connectionName_;
  bool open_ = false;
};

}  // namespace alg
