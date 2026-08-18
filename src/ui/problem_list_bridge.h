#pragma once

#include <QObject>
#include <QString>

// QML 题目列表面板：选题 + 筛选 + 刷新 + 进度文案。

namespace alg {

class ProblemListBridge : public QObject {
  Q_OBJECT
  Q_PROPERTY(QString keyword READ keyword WRITE setKeyword NOTIFY keywordChanged)
  Q_PROPERTY(int difficultyIndex READ difficultyIndex WRITE setDifficultyIndex NOTIFY
                 difficultyIndexChanged)
  Q_PROPERTY(QString progressText READ progressText NOTIFY progressChanged)
  Q_PROPERTY(bool progressVisible READ progressVisible NOTIFY progressChanged)

 public:
  explicit ProblemListBridge(QObject* parent = nullptr) : QObject(parent) {}

  QString keyword() const { return keyword_; }
  void setKeyword(const QString& k) {
    if (keyword_ == k) return;
    keyword_ = k;
    emit keywordChanged();
    emit keywordEdited(keyword_);
  }

  int difficultyIndex() const { return difficultyIndex_; }
  void setDifficultyIndex(int i) {
    if (difficultyIndex_ == i) return;
    difficultyIndex_ = i;
    emit difficultyIndexChanged();
    emit difficultyEdited(difficultyIndex_);
  }

  QString progressText() const { return progressText_; }
  bool progressVisible() const { return progressVisible_; }
  void setProgress(const QString& text, bool visible) {
    if (progressText_ == text && progressVisible_ == visible) return;
    progressText_ = text;
    progressVisible_ = visible;
    emit progressChanged();
  }

  Q_INVOKABLE void select(const QString& titleSlug) {
    if (!titleSlug.isEmpty()) emit problemSelected(titleSlug);
  }
  Q_INVOKABLE void refresh() { emit refreshRequested(true); }

 signals:
  void problemSelected(const QString& titleSlug);
  void keywordChanged();
  void keywordEdited(const QString& keyword);
  void difficultyIndexChanged();
  void difficultyEdited(int index);
  void progressChanged();
  void refreshRequested(bool force);

 private:
  QString keyword_;
  int difficultyIndex_ = 0;
  QString progressText_;
  bool progressVisible_ = false;
};

}  // namespace alg
