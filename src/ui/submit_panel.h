#pragma once

#include <QWidget>

#include "core/submission_service.h"

class QCheckBox;
class QFrame;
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
  // 审计 M4：提交失败内联提示（错误码 + 分级文案；错误详情放详情视图）
  void showError(int errorCode, const QString& message);
  // 审计 M5：历史提交详情（含源码快照），由组合根经 loadRecord 注入
  void showHistoryDetail(const SubmissionRecord& record);
  void setHistory(QVector<SubmissionRecord> records);

 signals:
  // 用户点击提交；参数 = 是否先跑本地测试（复选框状态）。
  void submitRequested(bool runLocalTestFirst);
  // 审计 M5：历史行点击，携带记录主键，组合根回读完整记录
  void historyRecordRequested(int recordId);

 private:
  QString detailText(const SubmissionRecord& record) const;
  void updateSubmitButton();

  QPushButton* submitButton_ = nullptr;
  QCheckBox* autoTestCheck_ = nullptr;
  QLabel* statusLabel_ = nullptr;
  QPlainTextEdit* detailView_ = nullptr;
  QListView* historyList_ = nullptr;
  SubmissionListModel* historyModel_ = nullptr;
  QFrame* errorFrame_ = nullptr;
  QLabel* errorLabel_ = nullptr;
  SubmissionService::State state_ = SubmissionService::State::Idle;
};

}  // namespace alg
