#pragma once

#include <QSortFilterProxyModel>

// 题目列表过滤 Proxy（TDD 6.12.5 MVD：Proxy 层）。
// 关键词仅匹配题号；难度与标签过滤仍可用。UI 输入只改本 Proxy 的过滤状态，不碰 Model。
// 说明：QSortFilterProxyModel::data() 默认透传源模型全部角色（含 StatusRole），无需额外映射。

namespace alg {

class ProblemFilterModel : public QSortFilterProxyModel {
  Q_OBJECT
 public:
  explicit ProblemFilterModel(QObject* parent = nullptr);

  void setKeyword(const QString& keyword);
  void setDifficulty(const QString& difficulty);  // easy/medium/hard/空（空 = 不过滤）
  void setTags(const QStringList& tags);          // 空 = 不过滤；否则需全部命中
  QHash<int, QByteArray> roleNames() const override;

 protected:
  bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override;

 private:
  QString keyword_;
  QString difficulty_;  // 小写
  QStringList tags_;    // 小写
};

}  // namespace alg
