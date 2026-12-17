#pragma once

#include <QColor>
#include <QObject>
#include <QString>
#include <QVariantList>

#include "common/problem.h"

// 题目详情 → QML：把 ProblemDetail 拆成可绑定属性；示例/模板用结构化数据，题面仍为 HTML。

namespace alg {

class ProblemDetailModel : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool hasDetail READ hasDetail NOTIFY changed)
  Q_PROPERTY(QString titleLine READ titleLine NOTIFY changed)
  Q_PROPERTY(QString difficultyLabel READ difficultyLabel NOTIFY changed)
  Q_PROPERTY(QColor difficultyColor READ difficultyColor NOTIFY changed)
  Q_PROPERTY(QString descriptionHtml READ descriptionHtml NOTIFY changed)
  Q_PROPERTY(QString cppTemplate READ cppTemplate NOTIFY changed)
  Q_PROPERTY(QVariantList examples READ examples NOTIFY changed)
  Q_PROPERTY(QStringList tags READ tags NOTIFY changed)
  Q_PROPERTY(QString emptyHint READ emptyHint CONSTANT)

 public:
  explicit ProblemDetailModel(QObject* parent = nullptr);

  bool hasDetail() const { return hasDetail_; }
  QString titleLine() const { return titleLine_; }
  QString difficultyLabel() const { return difficultyLabel_; }
  QColor difficultyColor() const { return difficultyColor_; }
  QString descriptionHtml() const { return descriptionHtml_; }
  QString cppTemplate() const { return cppTemplate_; }
  QVariantList examples() const { return examples_; }
  QStringList tags() const { return tags_; }
  QString emptyHint() const;

  void setDetail(const ProblemDetail& detail);
  void clear();
  ProblemExample exampleAt(int index) const;
  // 主题色变了：按 lastDetail_ 重算 descriptionHtml / 难度色
  void refreshTheme();

 signals:
  void changed();

 private:
  void rebuildFromDetail();

  ProblemDetail lastDetail_;
  bool hasDetail_ = false;
  QString titleLine_;
  QString difficultyLabel_;
  QColor difficultyColor_;
  QString descriptionHtml_;
  QString cppTemplate_;
  QVariantList examples_;
  QStringList tags_;
};

}  // namespace alg
