#include "ui/case_list_model.h"

#include <QColor>
#include <QHash>
#include <QPainter>
#include <QPixmap>

#include <utility>

#include "ui/theme_palette.h"

namespace alg {

CaseListModel::CaseListModel(QObject* parent) : QAbstractListModel(parent) {}

void CaseListModel::setCases(QVector<TestCase> cases) {
  beginResetModel();
  cases_ = std::move(cases);
  endResetModel();
}

void CaseListModel::clear() {
  setCases({});
  clearResults();
}

void CaseListModel::setResults(const QVector<TestResult>& results) {
  beginResetModel();
  resultsByFile_.clear();
  for (const TestResult& r : results) {
    if (r.caseIndex < 0 || r.caseId.isEmpty()) continue;  // 跳过汇总行
    resultsByFile_.insert(r.caseId, r);
  }
  endResetModel();
}

void CaseListModel::clearResults() {
  if (resultsByFile_.isEmpty()) return;
  beginResetModel();
  resultsByFile_.clear();
  endResetModel();
}

int CaseListModel::rowCount(const QModelIndex& parent) const {
  return parent.isValid() ? 0 : cases_.size();
}

CaseListModel::RunStatus CaseListModel::statusAt(int row) const {
  if (row < 0 || row >= cases_.size()) return RunStatus::NotRun;
  const TestCase& c = cases_.at(row);
  if (!c.enabled) return RunStatus::Disabled;
  const auto it = resultsByFile_.constFind(c.file);
  if (it == resultsByFile_.cend()) return RunStatus::NotRun;
  if (it->passed) return RunStatus::Passed;
  if (it->timedOut || it->crashed || it->expected.trimmed().isEmpty()) return RunStatus::Warning;
  return RunStatus::Failed;
}

QPixmap CaseListModel::statusDot(RunStatus status) {
  QColor color = theme::text2();
  switch (status) {
    case RunStatus::Passed:
      color = theme::easy();
      break;
    case RunStatus::Failed:
      color = theme::hard();
      break;
    case RunStatus::Warning:
      color = theme::medium();
      break;
    case RunStatus::Disabled:
    case RunStatus::NotRun:
      break;
  }
  constexpr int k = 12;
  QPixmap pm(k, k);
  pm.fill(Qt::transparent);
  QPainter p(&pm);
  p.setRenderHint(QPainter::Antialiasing);
  p.setPen(Qt::NoPen);
  p.setBrush(color);
  p.drawEllipse(1, 1, k - 2, k - 2);
  return pm;
}

QVariant CaseListModel::data(const QModelIndex& index, int role) const {
  if (!index.isValid() || index.row() < 0 || index.row() >= cases_.size()) return {};
  const TestCase& c = cases_.at(index.row());
  const RunStatus st = statusAt(index.row());
  switch (role) {
    case Qt::DisplayRole: {
      const QString source = c.source == QLatin1String("sample") ? QStringLiteral("示例")
                                                                 : QStringLiteral("自定义");
      if (c.enabled) return QStringLiteral("%1 · %2").arg(c.file, source);
      return QStringLiteral("%1 · %2 · 已停用").arg(c.file, source);
    }
    case Qt::DecorationRole:
      return statusDot(st);
    case Qt::ForegroundRole:
      return (st == RunStatus::Disabled) ? QColor(theme::text2()) : QVariant();
    case Qt::ToolTipRole: {
      switch (st) {
        case RunStatus::Passed:
          return QStringLiteral("通过");
        case RunStatus::Failed:
          return QStringLiteral("失败：点击查看期望 / 实际输出");
        case RunStatus::Warning:
          return QStringLiteral("需注意：期望为空或超时/异常");
        case RunStatus::Disabled:
          return QStringLiteral("已停用：不参与本地测试（可点「启用」恢复）");
        case RunStatus::NotRun:
        default:
          return QStringLiteral("尚未运行");
      }
    }
    case FileRole:
      return c.file;
    case InputRole:
      return c.input;
    case ExpectedRole:
      return c.expectedOutput;
    case EnabledRole:
      return c.enabled;
    case SourceRole:
      return c.source;
    case RunStatusRole:
      return static_cast<int>(st);
    case ActualRole: {
      const auto it = resultsByFile_.constFind(c.file);
      return it == resultsByFile_.cend() ? QString() : it->actual;
    }
    default:
      return {};
  }
}

QHash<int, QByteArray> CaseListModel::roleNames() const {
  return {
      {Qt::DisplayRole, "display"},
      {FileRole, "file"},
      {InputRole, "input"},
      {ExpectedRole, "expected"},
      {EnabledRole, "enabled"},
      {SourceRole, "source"},
      {RunStatusRole, "runStatus"},
      {ActualRole, "actual"},
  };
}

const TestCase& CaseListModel::caseAt(int row) const {
  static const TestCase empty;
  if (row < 0 || row >= cases_.size()) return empty;
  return cases_.at(row);
}

TestResult CaseListModel::resultForFile(const QString& file) const {
  return resultsByFile_.value(file);
}

bool CaseListModel::hasResultForFile(const QString& file) const {
  return resultsByFile_.contains(file);
}

int CaseListModel::passedCount() const {
  int n = 0;
  for (auto it = resultsByFile_.cbegin(); it != resultsByFile_.cend(); ++it)
    if (it->passed) ++n;
  return n;
}

void CaseListModel::refreshVisuals() {
  if (cases_.isEmpty()) return;
  emit dataChanged(index(0), index(cases_.size() - 1),
                   {Qt::DecorationRole, Qt::ForegroundRole, Qt::ToolTipRole});
}

}  // namespace alg
