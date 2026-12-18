#include "ui/submit_panel.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickWidget>
#include <QSizePolicy>
#include <QVBoxLayout>

#include "common/error_codes.h"
#include "ui/qml_theme.h"
#include "ui/qml_theme_apply.h"
#include "ui/submit_list_model.h"
#include "ui/submit_panel_bridge.h"
#include "ui/theme_palette.h"

namespace alg {

namespace {

QString statusDisplay(const QString& status) {
  if (status == QLatin1String("Accepted")) return QStringLiteral("通过");
  if (status == QLatin1String("Wrong Answer")) return QStringLiteral("答案错误");
  if (status == QLatin1String("Time Limit Exceeded")) return QStringLiteral("超出时间限制");
  if (status == QLatin1String("Memory Limit Exceeded")) return QStringLiteral("超出内存限制");
  if (status == QLatin1String("Runtime Error")) return QStringLiteral("运行错误");
  if (status == QLatin1String("Compile Error")) return QStringLiteral("编译错误");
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
  setMinimumHeight(0);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);

  historyModel_ = new SubmissionListModel(this);
  submitBridge_ = new SubmitPanelBridge(this);
  qmlTheme_ = new QmlTheme(this);
  submitBridge_->setStatus(tr("尚未提交"), theme::text1());
  submitBridge_->setDetailText({});
  submitBridge_->setError(false);
  submitBridge_->setSubmitChrome(true, tr("提交"));

  connect(submitBridge_, &SubmitPanelBridge::historyActivated, this,
          &SubmitPanel::historyRecordRequested);
  connect(submitBridge_, &SubmitPanelBridge::submitRequested, this, &SubmitPanel::submitRequested);
}

void SubmitPanel::setupQuickView() {
  quickView_ = new QQuickWidget(this);
  quickView_->setObjectName(QStringLiteral("submitQuick"));
  quickView_->setResizeMode(QQuickWidget::SizeRootObjectToView);
  quickView_->setClearColor(qmlTheme_->bg1());
  quickView_->setAttribute(Qt::WA_AlwaysStackOnTop, false);
  quickView_->setFocusPolicy(Qt::ClickFocus);

  QQmlEngine::setObjectOwnership(historyModel_, QQmlEngine::CppOwnership);
  QQmlEngine::setObjectOwnership(submitBridge_, QQmlEngine::CppOwnership);
  QQmlEngine::setObjectOwnership(qmlTheme_, QQmlEngine::CppOwnership);

  QQmlContext* ctx = quickView_->rootContext();
  ctx->setContextProperty(QStringLiteral("historyModel"), historyModel_);
  ctx->setContextProperty(QStringLiteral("submitBridge"), submitBridge_);
  ctx->setContextProperty(QStringLiteral("theme"), qmlTheme_);

  quickView_->setSource(QUrl(QStringLiteral("qrc:/qt/qml/AlgoIDE/qml/SubmitPane.qml")));
  if (quickView_->status() == QQuickWidget::Error) {
    const auto errs = quickView_->errors();
    QString msg = QStringLiteral("SubmitPane.qml load failed");
    for (const auto& e : errs) msg += QLatin1Char('\n') + e.toString();
    auto* fallback = new QLabel(msg, quickView_);
    fallback->setWordWrap(true);
    fallback->setStyleSheet(QStringLiteral("color:#f85149; padding:8px;"));
  }
  applyQmlThemeToQuickWidget(quickView_, qmlTheme_);
}

void SubmitPanel::showEvent(QShowEvent* event) {
  QWidget::showEvent(event);
  if (quickView_) return;
  setupQuickView();
  static_cast<QVBoxLayout*>(layout())->addWidget(quickView_, 1);
}

SubmitPanel::~SubmitPanel() {
  if (quickView_) {
    quickView_->setSource(QUrl());
    quickView_ = nullptr;
  }
}

bool SubmitPanel::autoTestEnabled() const {
  return submitBridge_ && submitBridge_->autoTestEnabled();
}

void SubmitPanel::setState(SubmissionService::State state) {
  state_ = state;
  submitBridge_->setStatus(stateText(state), theme::text1());
  updateSubmitButton();
}

void SubmitPanel::showResult(const SubmissionRecord& record) {
  submitBridge_->setError(false);
  submitBridge_->setStatus(record.status == QLatin1String("Timeout")
                               ? stateText(SubmissionService::State::Timeout)
                               : stateText(SubmissionService::State::Done),
                           theme::text1());
  submitBridge_->setDetailText(detailText(record));
}

void SubmitPanel::showError(int errorCode, const QString& message) {
  submitBridge_->setError(true, tr("%1\n（%2）").arg(message, err::errorText(errorCode)));
  submitBridge_->setDetailText(tr("提交失败：%1\n\n提示：网络问题请检查连接后重试；"
                                  "服务器错误请稍后再试；修改代码后可直接再次提交。")
                                   .arg(message));
}

void SubmitPanel::showHistoryDetail(const SubmissionRecord& record) {
  submitBridge_->setError(false);
  QString text = detailText(record);
  if (!record.sourceCode.isEmpty()) {
    text += QStringLiteral("\n\n================ 提交代码 ================\n");
    text += record.sourceCode;
  }
  submitBridge_->setDetailText(text);
}

void SubmitPanel::setHistory(QVector<SubmissionRecord> records) {
  historyModel_->setRecords(std::move(records));
}

void SubmitPanel::refreshTheme() {
  applyQmlThemeToQuickWidget(quickView_, qmlTheme_);
  submitBridge_->setStatus(submitBridge_->statusText(), theme::text1());
  if (submitBridge_->errorVisible()) {
    // 触发 QML 错误气泡重绘（bg2 / hard 随 theme.revision 更新）
    submitBridge_->setError(true, submitBridge_->errorText());
  }
}

QString SubmitPanel::detailText(const SubmissionRecord& record) const {
  if (record.status == QLatin1String("Timeout")) {
    return tr(
        "判题超时：OJ 长时间未返回结果，已停止轮询。\n"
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
  const bool inFlight =
      state_ == SubmissionService::State::Submitting || state_ == SubmissionService::State::Waiting;
  submitBridge_->setSubmitChrome(!inFlight, inFlight ? tr("提交中…") : tr("提交"));
}

}  // namespace alg
