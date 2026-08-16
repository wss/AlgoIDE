#include "ui/log_panel.h"

#include <QDateTime>
#include <QFile>
#include <QFont>
#include <QHBoxLayout>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSizePolicy>
#include <QTextBlock>
#include <QTextCursor>
#include <QTimer>
#include <QVBoxLayout>

#include "infra/log_service.h"
#include "ui/theme_palette.h"

namespace alg {

namespace {

QColor levelColor(const QString& line) {
  if (line.contains(QStringLiteral("[error]")) || line.contains(QStringLiteral("[critical]")))
    return theme::hard();
  if (line.contains(QStringLiteral("[warning]"))) return theme::medium();
  if (line.contains(QStringLiteral("[debug]"))) return theme::text2();
  return theme::text0();
}

}  // namespace

LogPanel::LogPanel(QWidget* parent) : QWidget(parent) {
  setMinimumHeight(0);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(6, 4, 6, 4);

  auto* buttonRow = new QHBoxLayout;
  followButton_ = new QPushButton(tr("跟随滚动：开"), this);
  followButton_->setCheckable(true);
  followButton_->setChecked(true);
  followButton_->setToolTip(tr("新日志到达时自动滚动到底部"));
  clearButton_ = new QPushButton(tr("清空显示"), this);
  buttonRow->addWidget(followButton_);
  buttonRow->addWidget(clearButton_);
  buttonRow->addStretch(1);
  layout->addLayout(buttonRow);

  view_ = new QPlainTextEdit(this);
  view_->setObjectName(QStringLiteral("logView"));
  view_->setReadOnly(true);
  view_->setCursorWidth(0);
  view_->setMinimumHeight(0);
  view_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  view_->setFont(QFont(QStringLiteral("Consolas"), 9));
  view_->setPlaceholderText(tr("尚无日志。运行、网络与提交事件会出现在这里。"));
  view_->setMaximumBlockCount(5000);  // 显示上限，防内存膨胀
  layout->addWidget(view_, 1);

  connect(followButton_, &QPushButton::toggled, this, [this](bool checked) {
    follow_ = checked;
    followButton_->setText(checked ? tr("跟随滚动：开") : tr("跟随滚动：关"));
    if (checked) {
      readNewLines();
      view_->verticalScrollBar()->setValue(view_->verticalScrollBar()->maximum());
    }
  });
  connect(clearButton_, &QPushButton::clicked, this, [this]() {
    view_->clear();
    // 清空显示后从头继续读（offset 保持在文件尾部语义：重新定位到当前文件头则重复展示旧内容；
    // 这里改为跳到文件尾，仅展示清空之后的新日志）
    QFile f(LogService::logFilePath());
    offset_ = f.exists() ? f.size() : 0;
  });

  pollTimer_ = new QTimer(this);
  pollTimer_->setInterval(500);
  connect(pollTimer_, &QTimer::timeout, this, &LogPanel::pollFile);
  pollTimer_->start();

  readNewLines();
}

void LogPanel::appendSystemInfo(const QStringList& lines) {
  const QString ts =
      QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
  for (const QString& line : lines)
    appendLine(QStringLiteral("[%1] [info] [sys] %2").arg(ts, line));
}

void LogPanel::pollFile() {
  readNewLines();
}

void LogPanel::readNewLines() {
  const QString path = LogService::logFilePath();
  if (path.isEmpty()) return;
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) return;
  const qint64 size = file.size();
  if (size < offset_) {
    // 日志轮转/截断 → 从头重读
    offset_ = 0;
  }
  if (offset_ >= size) return;
  file.seek(offset_);
  const QByteArray data = file.read(size - offset_);
  offset_ = size;
  const QString text = QString::fromUtf8(data);
  const QStringList lines = text.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
  for (const QString& line : lines) appendLine(line);

  if (follow_)
    view_->verticalScrollBar()->setValue(view_->verticalScrollBar()->maximum());
}

void LogPanel::appendLine(const QString& line) {
  QTextCursor cursor(view_->document());
  cursor.movePosition(QTextCursor::End);
  QTextCharFormat format;
  format.setForeground(levelColor(line));
  cursor.insertText(line + QLatin1Char('\n'), format);
}

void LogPanel::refreshTheme() {
  // 已插入的日志行颜色在插入时固化；主题切换后按行内容重取 level 色并回填。
  if (!view_) return;
  QTextCursor cursor(view_->document());
  for (QTextBlock block = view_->document()->begin(); block.isValid(); block = block.next()) {
    cursor.setPosition(block.position());
    cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
    QTextCharFormat format;
    format.setForeground(levelColor(block.text()));
    cursor.mergeCharFormat(format);
  }
}

}  // namespace alg
