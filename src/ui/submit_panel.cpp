#include "ui/submit_panel.h"

#include <QCheckBox>
#include <QFont>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QListView>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include "ui/submit_list_model.h"
#include "ui/theme_palette.h"

namespace alg {

namespace {

// submission.status → 中文展示（TDD 8.2 取值）
QString statusDisplay(const QString& status) {
  if (status == QLatin1String("Accepted")) return QStringLiteral("Accepted（通过）");
  if (status == QLatin1String("Wrong Answer")) return QStringLiteral("Wrong Answer（答案错误）");
  if (status == QLatin1String("Time Limit Exceeded"))
    return QStringLiteral("Time Limit Exceeded（超出时间限制）");
  if (status == QLatin1String("Memory Limit Exceeded"))
    return QStringLiteral("Memory Limit Exceeded（超出内存限制）");
  if (status == QLatin1String("Runtime Error")) return QStringLiteral("Runtime Error（运行错误）");
  if (status == QLatin1String("Compile Error")) return QStringLiteral("Compile Error（编译错误）");
  if (status == QLatin1String("Pending")) return QStringLiteral("等待判题");
  if (status == QLatin1String("Timeout")) return QStringLiteral("判题超时");
  return status;
}

QString stateText(SubmissionService::State state) {
  switch (state) {
    case SubmissionService::State::Submitting:
      return QStringLiteral("提交中…");
    case SubmissionService::State::Waiting:
      return QStringLiteral("已提交，等待判题结果…");
    case SubmissionService::State::Done:
      return QStringLiteral("判题完成");
    case SubmissionService::State::Timeout:
      return QStringLiteral("判题超时（记录已保留，可重新提交）");
    case SubmissionService::State::Error:
      return QStringLiteral("提交失败（可重新提交）");
    default:
      return QStringLiteral("尚未提交");
  }
}

}  // namespace

SubmitPanel::SubmitPanel(QWidget* parent) : QWidget(parent) {
  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(6, 4, 6, 4);

  auto* buttonRow = new QHBoxLayout;
  submitButton_ = new QPushButton(tr("提交"), this);
  submitButton_->setObjectName(QStringLiteral("primaryButton"));
  buttonRow->addWidget(submitButton_);
  autoTestCheck_ = new QCheckBox(tr("提交前先跑本地测试"), this);
  autoTestCheck_->setChecked(true);  // PRD 8.6：默认提交前自动执行一次本地测试，可跳过
  autoTestCheck_->setToolTip(tr("本地测试有失败用例时会先向你确认"));
  buttonRow->addWidget(autoTestCheck_);
  statusLabel_ = new QLabel(tr("尚未提交"), this);
  statusLabel_->setStyleSheet(QStringLiteral("color: %1;").arg(theme::text1().name()));
  buttonRow->addWidget(statusLabel_);
  buttonRow->addStretch(1);
  layout->addLayout(buttonRow);

  detailView_ = new QPlainTextEdit(this);
  detailView_->setReadOnly(true);
  detailView_->setFont(QFont(QStringLiteral("Consolas"), 10));
  detailView_->setPlaceholderText(tr("判题结果将显示在这里（状态、通过用例数、耗时、失败输出等）"));
  layout->addWidget(detailView_, 2);

  auto* historyLabel = new QLabel(tr("提交历史"), this);
  historyLabel->setStyleSheet(QStringLiteral("color: %1;").arg(theme::text1().name()));
  layout->addWidget(historyLabel);
  historyModel_ = new SubmissionListModel(this);
  historyList_ = new QListView(this);
  historyList_->setObjectName(QStringLiteral("submissionList"));
  historyList_->setModel(historyModel_);
  layout->addWidget(historyList_, 3);

  connect(submitButton_, &QPushButton::clicked, this,
          [this]() { emit submitRequested(autoTestCheck_->isChecked()); });
}

bool SubmitPanel::autoTestEnabled() const {
  return autoTestCheck_->isChecked();
}

void SubmitPanel::setState(SubmissionService::State state) {
  state_ = state;
  statusLabel_->setText(stateText(state));
  updateSubmitButton();
}

void SubmitPanel::showResult(const SubmissionRecord& record) {
  statusLabel_->setText(
      record.status == QLatin1String("Timeout") ? stateText(SubmissionService::State::Timeout)
                                                : stateText(SubmissionService::State::Done));
  detailView_->setPlainText(detailText(record));
}

void SubmitPanel::showError(const QString& message) {
  statusLabel_->setText(message);
}

void SubmitPanel::setHistory(QVector<SubmissionRecord> records) {
  historyModel_->setRecords(std::move(records));
}

QString SubmitPanel::detailText(const SubmissionRecord& record) const {
  if (record.status == QLatin1String("Timeout")) {
    return tr("判题超时：OJ 长时间未返回结果，已停止轮询。\n"
              "提交记录已保留在本地，可点击“提交”重新提交（无需重写代码）。");
  }
  if (record.status == QLatin1String("Pending")) {
    return tr("已提交，等待判题结果…");
  }
  QString text = tr("状态：%1\n").arg(statusDisplay(record.status));

  const QJsonDocument doc = QJsonDocument::fromJson(record.detail.toUtf8());
  if (doc.isObject()) {
    const QJsonObject o = doc.object();
    if (o.value("totalTestcases").toInt() > 0) {
      text += tr("通过用例：%1 / %2\n")
                  .arg(o.value("totalCorrect").toInt())
                  .arg(o.value("totalTestcases").toInt());
    }
    if (!o.value("runtime").toString().isEmpty())
      text += tr("耗时：%1\n").arg(o.value("runtime").toString());
    if (!o.value("memory").toString().isEmpty())
      text += tr("内存：%1\n").arg(o.value("memory").toString());
    if (!o.value("codeOutput").toString().isEmpty())
      text += tr("期望输出：%1\n").arg(o.value("codeOutput").toString());
    if (!o.value("codeAnswer").toString().isEmpty())
      text += tr("实际输出：%1\n").arg(o.value("codeAnswer").toString());
    if (!o.value("compileError").toString().isEmpty())
      text += tr("编译错误：%1\n").arg(o.value("compileError").toString());
    if (!o.value("runtimeError").toString().isEmpty())
      text += tr("运行时错误：%1\n").arg(o.value("runtimeError").toString());
  }
  if (!record.submittedAt.isEmpty()) text += tr("提交时间：%1\n").arg(record.submittedAt);
  if (!record.judgedAt.isEmpty()) text += tr("判题时间：%1\n").arg(record.judgedAt);
  return text.trimmed();
}

void SubmitPanel::updateSubmitButton() {
  const bool inFlight = state_ == SubmissionService::State::Submitting ||
                        state_ == SubmissionService::State::Waiting;
  submitButton_->setEnabled(!inFlight);
  submitButton_->setText(inFlight ? tr("提交中…") : tr("提交"));
}

}  // namespace alg
