#include "ui/problem_list_model.h"

namespace alg {

namespace {

bool sameTags(const QVector<ProblemTag>& lhs, const QVector<ProblemTag>& rhs) {
  if (lhs.size() != rhs.size()) return false;
  for (int i = 0; i < lhs.size(); ++i) {
    if (lhs.at(i).slug != rhs.at(i).slug || lhs.at(i).name != rhs.at(i).name ||
        lhs.at(i).translatedName != rhs.at(i).translatedName)
      return false;
  }
  return true;
}

bool sameExceptStatus(const Problem& lhs, const Problem& rhs) {
  return lhs.frontendId == rhs.frontendId && lhs.title == rhs.title && lhs.titleCn == rhs.titleCn &&
         lhs.titleSlug == rhs.titleSlug && lhs.difficulty == rhs.difficulty &&
         lhs.paidOnly == rhs.paidOnly && sameTags(lhs.tags, rhs.tags);
}

}  // namespace

ProblemListModel::ProblemListModel(QObject* parent) : QAbstractListModel(parent) {}

void ProblemListModel::setProblems(QVector<Problem> problems) {
  // V1.9 状态快刷会重新读取整份缓存，但通常只有 status 变化。保留模型映射，
  // 逐行发 StatusRole，避免 4500+ 行第二次 reset 造成的代理索引与 QML 内存峰值。
  bool statusOnly = problems_.size() == problems.size();
  for (int row = 0; statusOnly && row < problems.size(); ++row)
    statusOnly = sameExceptStatus(problems_.at(row), problems.at(row));
  if (statusOnly) {
    for (int row = 0; row < problems.size(); ++row) {
      if (problems_.at(row).status == problems.at(row).status) continue;
      problems_[row].status = problems.at(row).status;
      const QModelIndex changed = index(row, 0);
      emit dataChanged(changed, changed, {StatusRole});
    }
    return;
  }

  beginResetModel();
  problems_ = std::move(problems);
  endResetModel();
}

int ProblemListModel::rowCount(const QModelIndex& parent) const {
  if (parent.isValid()) return 0;
  return problems_.size();
}

QVariant ProblemListModel::data(const QModelIndex& index, int role) const {
  if (!index.isValid() || index.row() < 0 || index.row() >= problems_.size()) return {};
  const Problem& p = problems_.at(index.row());
  switch (role) {
    case TitleSlugRole:
      return p.titleSlug;
    case FrontendIdRole:
      return p.frontendId;
    case TitleRole:
      return p.title;
    case DifficultyRole:
      return p.difficulty.toLower();
    case TranslatedTitleRole:
      return p.displayTitle();  // cn 有中文标题用中文，否则回退英文（PRD 8.1 V1.4）
    case TagsRole: {
      QStringList names;
      names.reserve(p.tags.size());
      for (const auto& t : p.tags) names << t.name;
      return names;
    }
    case StatusRole:
      return p.status;
    case PaidOnlyRole:
      return p.paidOnly;
    case TagKeysRole: {
      QStringList keys;
      for (const auto& t : p.tags) {
        for (const QString& value : {t.slug, t.name, t.translatedName})
          if (!value.isEmpty()) keys << value;
      }
      keys.removeDuplicates();
      return keys;
    }
    default:
      return {};
  }
}

QHash<int, QByteArray> ProblemListModel::roleNames() const {
  return {
      {TitleSlugRole, "titleSlug"}, {FrontendIdRole, "frontendId"},
      {TitleRole, "title"},         {DifficultyRole, "difficulty"},
      {TagsRole, "tags"},           {TranslatedTitleRole, "translatedTitle"},
      {StatusRole, "status"},       {PaidOnlyRole, "paidOnly"},
      {TagKeysRole, "tagKeys"},
  };
}

const Problem* ProblemListModel::problemAt(int row) const {
  if (row < 0 || row >= problems_.size()) return nullptr;
  return &problems_.at(row);
}

QString ProblemListModel::titleSlugAt(int row) const {
  const Problem* p = problemAt(row);
  return p ? p->titleSlug : QString();
}

}  // namespace alg
