#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

namespace alg {

enum class ToolchainStatus { Ready, Missing, Broken };

struct ToolchainInfo {
  ToolchainStatus status = ToolchainStatus::Missing;
  QString compilerPath;  // g++.exe 全路径（Ready 时有效）
  QString debuggerPath;  // gdb.exe（与 g++ 同 bin，缺失则为空）
  QString binDir;        // 检测到的 bin 目录
  QString version;       // 如 "13.1.0"
  QString error;
};

// 工具链管理（TDD 6.5 / PRD 16-17）：启动 Health Check、Ready/Missing/Broken
// 状态机；先复用 PATH/常见目录/内置 toolchains/mingw，检测不到则 Missing。
class ToolchainManager : public QObject {
  Q_OBJECT

 public:
  explicit ToolchainManager(QObject* parent = nullptr);

  ToolchainInfo detect(const QStringList& extraCandidates = {});
  ToolchainInfo info() const { return info_; }
  QString compilerPath() const { return info_.compilerPath; }
  QString debuggerPath() const { return info_.debuggerPath; }

 signals:
  void statusChanged(alg::ToolchainInfo info);

 private:
  static QStringList defaultCandidates();
  static ToolchainInfo probeCompiler(const QString& gxxPath);

  ToolchainInfo info_;
};

}  // namespace alg
