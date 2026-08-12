#include "ui/problem_list_model.h"

namespace alg {

ProblemListModel::ProblemListModel(QObject* parent) : QAbstractListModel(parent) {}

void ProblemListModel::setProblems(QVector<Problem> problems) {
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
      return p.title;  // Problem 目前未携带中文标题，先回退英文（联调回填后修正）
    case TagsRole: {
      QStringList names;
      names.reserve(p.tags.size());
      for (const auto& t : p.tags) names << t.name;
      return names;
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
