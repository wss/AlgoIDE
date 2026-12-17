#include "ui/problem_filter_model.h"

#include <QAbstractItemModel>

#include "ui/problem_list_model.h"

namespace alg {

ProblemFilterModel::ProblemFilterModel(QObject* parent) : QSortFilterProxyModel(parent) {}

QHash<int, QByteArray> ProblemFilterModel::roleNames() const {
  if (const QAbstractItemModel* source = sourceModel()) return source->roleNames();
  return QSortFilterProxyModel::roleNames();
}

void ProblemFilterModel::setKeyword(const QString& keyword) {
  keyword_ = keyword.trimmed();
  invalidateFilter();
}

void ProblemFilterModel::setDifficulty(const QString& difficulty) {
  difficulty_ = difficulty.toLower();
  invalidateFilter();
}

void ProblemFilterModel::setTags(const QStringList& tags) {
  tags_.clear();
  tags_.reserve(tags.size());
  for (const QString& t : tags) tags_.append(t.toLower());
  invalidateFilter();
}

bool ProblemFilterModel::filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const {
  const QAbstractItemModel* source = sourceModel();
  if (!source) return false;
  const QModelIndex idx = source->index(sourceRow, 0, sourceParent);

  // 难度过滤
  if (!difficulty_.isEmpty()) {
    const QString d = source->data(idx, ProblemListModel::DifficultyRole).toString();
    if (d != difficulty_) return false;
  }

  // 关键词：题号 / 英文标题 / 中文展示标题 / slug，大小写不敏感。
  if (!keyword_.isEmpty()) {
    const QString frontendId = source->data(idx, ProblemListModel::FrontendIdRole).toString();
    const QString title = source->data(idx, ProblemListModel::TitleRole).toString();
    const QString titleCn = source->data(idx, ProblemListModel::TranslatedTitleRole).toString();
    const QString slug = source->data(idx, ProblemListModel::TitleSlugRole).toString();
    const bool hit = frontendId.contains(keyword_, Qt::CaseInsensitive) ||
                     title.contains(keyword_, Qt::CaseInsensitive) ||
                     titleCn.contains(keyword_, Qt::CaseInsensitive) ||
                     slug.contains(keyword_, Qt::CaseInsensitive);
    if (!hit) return false;
  }

  // 标签：全部命中；slug / 英文名 / 中文名均可作为筛选键。
  if (!tags_.isEmpty()) {
    const QStringList problemTags = source->data(idx, ProblemListModel::TagKeysRole).toStringList();
    for (const QString& tag : tags_) {
      bool hit = false;
      for (const QString& t : problemTags) {
        if (t.toLower() == tag) {
          hit = true;
          break;
        }
      }
      if (!hit) return false;
    }
  }
  return true;
}

}  // namespace alg
