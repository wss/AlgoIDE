#include "ui/problem_detail_model.h"

#include <QVariantMap>

#include "ui/theme_palette.h"

namespace alg {
namespace {

QString localizedDifficulty(const QString& difficulty) {
  const QString d = difficulty.toLower();
  if (d == QLatin1String("easy")) return QStringLiteral("简单");
  if (d == QLatin1String("medium")) return QStringLiteral("中等");
  if (d == QLatin1String("hard")) return QStringLiteral("困难");
  return difficulty.toUpper();
}

QString wrapDescription(const QString& fragment) {
  // RichText 子集：包一层前景色，贴近原 QTextBrowser 观感
  return QStringLiteral("<div style='color:%1;font-size:14px;line-height:1.55;'>%2</div>")
      .arg(theme::text0().name(), fragment);
}

}  // namespace

ProblemDetailModel::ProblemDetailModel(QObject* parent) : QObject(parent) {
  clear();
}

QString ProblemDetailModel::emptyHint() const {
  return QStringLiteral("从左侧选择一道题，开始练习");
}

void ProblemDetailModel::setDetail(const ProblemDetail& detail) {
  lastDetail_ = detail;
  hasDetail_ = true;
  rebuildFromDetail();
}

void ProblemDetailModel::clear() {
  lastDetail_ = {};
  hasDetail_ = false;
  titleLine_.clear();
  difficultyLabel_.clear();
  difficultyColor_ = theme::text1();
  descriptionHtml_.clear();
  cppTemplate_.clear();
  examples_.clear();
  tags_.clear();
  emit changed();
}

void ProblemDetailModel::refreshTheme() {
  if (hasDetail_) {
    rebuildFromDetail();
  } else {
    difficultyColor_ = theme::text1();
    emit changed();
  }
}

ProblemExample ProblemDetailModel::exampleAt(int index) const {
  if (!hasDetail_ || index < 0) return {};
  if (!lastDetail_.examples.isEmpty()) {
    return index < lastDetail_.examples.size() ? lastDetail_.examples.at(index)
                                               : ProblemExample{};
  }
  return index == 0 && !lastDetail_.sampleTestCase.isEmpty()
             ? ProblemExample{lastDetail_.sampleTestCase, QString()}
             : ProblemExample{};
}

void ProblemDetailModel::rebuildFromDetail() {
  const ProblemDetail& detail = lastDetail_;
  const QString title =
      detail.translatedTitle.isEmpty() ? detail.title : detail.translatedTitle;
  titleLine_ = QStringLiteral("#%1  %2").arg(detail.frontendId, title);

  const QString d = detail.difficulty.toLower();
  difficultyLabel_ = d.isEmpty() ? QString() : localizedDifficulty(d);
  difficultyColor_ = theme::difficultyColor(d);

  tags_.clear();
  for (const ProblemTag& tag : detail.tags) {
    const QString label = !tag.translatedName.isEmpty()
                              ? tag.translatedName
                              : (!tag.name.isEmpty() ? tag.name : tag.slug);
    if (!label.isEmpty() && !tags_.contains(label)) tags_.append(label);
  }

  const QString description =
      !detail.translatedContent.isEmpty() ? detail.translatedContent : detail.content;
  descriptionHtml_ = wrapDescription(description);

  examples_.clear();
  if (!detail.examples.isEmpty()) {
    for (const ProblemExample& ex : detail.examples) {
      QVariantMap row;
      row.insert(QStringLiteral("input"), ex.input);
      row.insert(QStringLiteral("output"), ex.output);
      examples_.append(row);
    }
  } else if (!detail.sampleTestCase.isEmpty()) {
    QVariantMap row;
    row.insert(QStringLiteral("input"), detail.sampleTestCase);
    row.insert(QStringLiteral("output"), QString());
    examples_.append(row);
  }

  cppTemplate_.clear();
  for (const auto& s : detail.codeSnippets) {
    if (s.langSlug == QLatin1String("cpp")) {
      cppTemplate_ = s.code;
      break;
    }
  }

  emit changed();
}

}  // namespace alg
