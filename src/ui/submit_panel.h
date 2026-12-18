#pragma once

#include <QWidget>

#include "core/submission_service.h"

class QQuickWidget;

namespace alg {

class QmlTheme;
class SubmissionListModel;
class SubmitPanelBridge;

class SubmitPanel : public QWidget {
  Q_OBJECT

 public:
  explicit SubmitPanel(QWidget* parent = nullptr);
  ~SubmitPanel() override;

  bool autoTestEnabled() const;

  void setState(SubmissionService::State state);
  void showResult(const SubmissionRecord& record);
  void showError(int errorCode, const QString& message);
  void showHistoryDetail(const SubmissionRecord& record);
  void setHistory(QVector<SubmissionRecord> records);
  void refreshTheme();

 signals:
  void submitRequested(bool runLocalTestFirst);
  void historyRecordRequested(int recordId);

 protected:
  void showEvent(QShowEvent* event) override;

 private:
  QString detailText(const SubmissionRecord& record) const;
  void updateSubmitButton();
  void setupQuickView();

  QQuickWidget* quickView_ = nullptr;
  SubmissionListModel* historyModel_ = nullptr;
  SubmitPanelBridge* submitBridge_ = nullptr;
  QmlTheme* qmlTheme_ = nullptr;
  SubmissionService::State state_ = SubmissionService::State::Idle;
};

}  // namespace alg
