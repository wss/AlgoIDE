#pragma once

#include <QAbstractListModel>
#include <QStyledItemDelegate>
#include <QWidget>

#include "plugins/editor_plugin_api.h"

class QListView;

namespace alg {

// 补全候选列表模型（MVD，TDD 6.12.5 应用于补全弹窗）。
class CompletionListModel : public QAbstractListModel {
  Q_OBJECT

 public:
  enum Roles {
    TextRole = Qt::UserRole + 1,
    DisplayRole,  // 展示文本
    KindRole,     // keyword/type/function/variable/member/constant
    DetailRole,   // 右侧灰字
  };

  explicit CompletionListModel(QObject* parent = nullptr);

  void setCandidates(QVector<alg::editor::CompletionCandidate> candidates);

  int rowCount(const QModelIndex& parent = QModelIndex()) const override;
  QVariant data(const QModelIndex& index, int role) const override;
  QString textAt(int row) const;

 private:
  QVector<alg::editor::CompletionCandidate> candidates_;
};

// 补全候选绘制：文本 + kind 徽标（语义色）+ detail 灰字右对齐。
class CompletionItemDelegate : public QStyledItemDelegate {
  Q_OBJECT

 public:
  explicit CompletionItemDelegate(QObject* parent = nullptr);

  void paint(QPainter* painter, const QStyleOptionViewItem& option,
             const QModelIndex& index) const override;
  QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;
};

// 补全弹出菜单（TDD 6.13 / neovim 风格）：
// 无焦点弹窗（键盘焦点始终留在编辑器，按键由编辑器转发），
// 支持 Up/Down 导航、Enter/Tab 接受、Esc 关闭、鼠标点击选择。
class CompletionPopup : public QWidget {
  Q_OBJECT

 public:
  explicit CompletionPopup(QWidget* editor);

  void setCandidates(const QVector<alg::editor::CompletionCandidate>& candidates);
  void selectFirst();
  void selectNext(int delta);  // +1 下 / -1 上
  QString currentText() const;
  bool hasCandidates() const;
  int visibleRows() const;
  void refreshTheme();

 signals:
  void candidateAccepted(const QString& text);

 protected:
  bool event(QEvent* event) override;
  void paintEvent(QPaintEvent* event) override;
  void hideEvent(QHideEvent* event) override;

 private:
  QListView* list_ = nullptr;
  CompletionListModel* model_ = nullptr;
};

}  // namespace alg
