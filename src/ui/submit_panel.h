#pragma once

#include <QWidget>

#include "core/submission_service.h"

class QCheckBox;
class QLabel;
class QListView;
class QPlainTextEdit;
class QPushButton;

namespace alg {

class SubmissionListModel;

// 提交面板（TDD 6.9 / 7.1）：提交按钮 + 提交前本地测试开关 + 当前判题状态/详情
// + 提交历史列表（MVD）。数据由 Application 经信号注入（TDD 6.12.3），
// 本类不直接持有核心服务。
class SubmitPanel : public QWidget {
  Q_OBJECT

 public:
  explicit SubmitPanel(QWidget* parent = nullptr);

  bool autoTestEnabled() const;

  // 服务状态机 → 按钮/状态文案
  void setState(SubmissionService::State state);
  // 当前判题结果详情（Done / Timeout）
  void showResult(const SubmissionRecord& record);
  void showError(const QString& message);
  void setHistory(QVector<SubmissionRecord> records);

 signals:
  // 用户点击提交；参数 = 是否先跑本地测试（复选框状态）。
  void submitRequested(bool runLocalTestFirst);

 private:
  QString detailText(const SubmissionRecord& record) const;
  void updateSubmitButton();

  QPushButton* submitButton_ = nullptr;
  QCheckBox* autoTestCheck_ = nullptr;
  QLabel* statusLabel_ = nullptr;
  QPlainTextEdit* detailView_ = nullptr;
  QListView* historyList_ = nullptr;
  SubmissionListModel* historyModel_ = nullptr;
  SubmissionService::State state_ = SubmissionService::State::Idle;
};

}  // namespace alg
