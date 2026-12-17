#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

// QML 题目列表面板：选题 + 关键词/难度/标签筛选 + 刷新 + 进度文案。

namespace alg {

class ProblemListBridge : public QObject {
  Q_OBJECT
  Q_PROPERTY(QString keyword READ keyword WRITE setKeyword NOTIFY keywordChanged)
  Q_PROPERTY(int difficultyIndex READ difficultyIndex WRITE setDifficultyIndex NOTIFY
                 difficultyIndexChanged)
  Q_PROPERTY(QStringList availableTags READ availableTags NOTIFY availableTagsChanged)
  Q_PROPERTY(int tagIndex READ tagIndex WRITE setTagIndex NOTIFY tagIndexChanged)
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
    i = qBound(0, i, 3);
    if (difficultyIndex_ == i) return;
    difficultyIndex_ = i;
    emit difficultyIndexChanged();
    emit difficultyEdited(difficultyIndex_);
  }

  QStringList availableTags() const { return availableTags_; }
  int tagIndex() const { return tagIndex_; }
  void setTagIndex(int i) {
    i = qBound(0, i, availableTags_.size() - 1);
    if (tagIndex_ == i) return;
    tagIndex_ = i;
    emit tagIndexChanged();
    emit tagEdited(tagKeys_.value(tagIndex_));
  }

  void setAvailableTags(const QStringList& labels, const QStringList& keys) {
    Q_ASSERT(labels.size() == keys.size());
    Q_ASSERT(!keys.isEmpty() && keys.first().isEmpty());
    const QString selected = tagKeys_.value(tagIndex_);
    if (availableTags_ != labels) {
      availableTags_ = labels;
      tagKeys_ = keys;
      emit availableTagsChanged();
    } else {
      tagKeys_ = keys;
    }
    int index = selected.isEmpty() ? 0 : tagKeys_.indexOf(selected);
    if (index < 0) index = 0;  // 刷新后标签消失时回退“全部标签”。
    setTagIndex(index);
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
  Q_INVOKABLE void clearFilters() {
    setKeyword(QString());
    setDifficultyIndex(0);
    setTagIndex(0);
  }

 signals:
  void problemSelected(const QString& titleSlug);
  void keywordChanged();
  void keywordEdited(const QString& keyword);
  void difficultyIndexChanged();
  void difficultyEdited(int index);
  void availableTagsChanged();
  void tagIndexChanged();
  void tagEdited(const QString& tagKey);
  void progressChanged();
  void refreshRequested(bool force);

 private:
  QString keyword_;
  int difficultyIndex_ = 0;
  QStringList availableTags_{QStringLiteral("全部标签")};
  QStringList tagKeys_{QString()};
  int tagIndex_ = 0;
  QString progressText_;
  bool progressVisible_ = false;
};

}  // namespace alg
