#pragma once

#include <QAbstractListModel>

#include "common/problem.h"

// 题目列表 Model（TDD 6.12.5 MVD：Model 层）。
// 只持有数据与角色定义，不依赖具体 View；展示文本由 Delegate 从角色取值渲染。
// 数据来源：ProblemService::listReady → setProblems()（可重复调用，内部走 beginResetModel）。

namespace alg {

class ProblemListModel : public QAbstractListModel {
  Q_OBJECT
 public:
  enum Roles {
    TitleSlugRole = Qt::UserRole + 1,  // 题目唯一标识（点击 / 打开工作区用）
    FrontendIdRole,                    // "1"
    TitleRole,                         // 英文标题
    DifficultyRole,                    // easy / medium / hard（小写）
    TagsRole,                          // QStringList（标签英文名）
    TranslatedTitleRole,               // cn 站点中文标题，可空
    StatusRole,                        // 做题状态 "AC"/"NOT_STARTED"/"TRIED"（列表右侧 ✅ 标记）
    PaidOnlyRole,                      // 会员题：社区版只展示标识并跳转官方页面
    TagKeysRole,                       // 标签 slug / 英文名 / 中文名（筛选用）
  };

  explicit ProblemListModel(QObject* parent = nullptr);

  void setProblems(QVector<Problem> problems);

  int rowCount(const QModelIndex& parent = QModelIndex()) const override;
  QVariant data(const QModelIndex& index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

  const Problem* problemAt(int row) const;
  QString titleSlugAt(int row) const;

 private:
  QVector<Problem> problems_;
};

}  // namespace alg
