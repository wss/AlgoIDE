#include "ui/problem_detail_panel.h"

#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QTextBrowser>
#include <QVBoxLayout>

#include "ui/theme_palette.h"

namespace alg {

namespace {

// 深色主题的文档 HTML 外壳：正文走 QSS 全局色，代码块用等宽字体 + 面板底色
QString wrapDocument(const QString& body) {
  return QStringLiteral(
             "<html><body style='margin:8px;'>"
             "%1"
             "</body></html>")
      .arg(body);
}

QString esc(const QString& text) {
  return text.toHtmlEscaped();
}

// 等宽块（示例输入/输出、代码模板共用）
QString preBlock(const QString& content) {
  return QStringLiteral(
             "<pre style='background:%1;color:%2;padding:10px;"
             "border:1px solid %3;'>%4</pre>")
      .arg(theme::bg2().name(), theme::text0().name(), theme::bg3().name(), esc(content));
}

// 难度本地化：easy/medium/hard → 简单/中等/困难（中文界面不展示英文大写）
QString localizedDifficulty(const QString& difficulty) {
  const QString d = difficulty.toLower();
  if (d == "easy") return QStringLiteral("简单");
  if (d == "medium") return QStringLiteral("中等");
  if (d == "hard") return QStringLiteral("困难");
  return difficulty.toUpper();
}

}  // namespace

ProblemDetailPanel::ProblemDetailPanel(QWidget* parent) : QWidget(parent) {
  setObjectName("detailPanel");  // 右侧内容区（theme.qss 独立配色：左缘分隔线）

  auto* section = new QLabel(tr("题目"), this);
  section->setObjectName(QStringLiteral("panelTitle"));

  titleLabel_ = new QLabel(this);
  titleLabel_->setObjectName("detailTitle");
  titleLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);

  difficultyLabel_ = new QLabel(this);
  difficultyLabel_->setObjectName("detailDifficulty");

  auto* header = new QHBoxLayout;
  header->setContentsMargins(0, 0, 0, 0);
  header->addWidget(titleLabel_, 1);
  header->addWidget(difficultyLabel_, 0, Qt::AlignTop);

  browser_ = new QTextBrowser(this);
  browser_->setOpenExternalLinks(true);
  browser_->setFrameShape(QFrame::NoFrame);

  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(12, 8, 12, 0);
  layout->addWidget(section);
  layout->addLayout(header);
  layout->addWidget(browser_, 1);

  showEmpty();
}

void ProblemDetailPanel::showEmpty() {
  hasDetail_ = false;
  lastDetail_ = {};
  titleLabel_->setText(tr("AlgoIDE"));
  difficultyLabel_->clear();
  browser_->setHtml(wrapDocument(QStringLiteral("<p style='color:%1;font-size:15px;'>%2</p>")
                                     .arg(theme::text2().name())
                                     .arg(tr("从左侧选择一道题，开始练习"))));
}

void ProblemDetailPanel::refreshTheme() {
  // 审计 M16：主题切换时按当前调色板重渲染（HTML 内联色随主题变化）
  if (hasDetail_) {
    showDetail(lastDetail_);
  } else {
    showEmpty();
  }
}

void ProblemDetailPanel::showDetail(const ProblemDetail& detail) {
  lastDetail_ = detail;
  hasDetail_ = true;
  // cn 站点有中文标题时优先展示（PRD 8.1 V1.4），回退英文
  const QString title =
      detail.translatedTitle.isEmpty() ? detail.title : detail.translatedTitle;
  titleLabel_->setText(QStringLiteral("#%1  %2").arg(detail.frontendId, esc(title)));

  const QString d = detail.difficulty.toLower();
  difficultyLabel_->setText(d.isEmpty() ? QString() : localizedDifficulty(d));
  difficultyLabel_->setStyleSheet(
      QStringLiteral("color:%1; font-weight:600;").arg(theme::difficultyColor(d).name()));

  renderHtml(detail);
}

void ProblemDetailPanel::renderHtml(const ProblemDetail& detail) {
  // 描述：cn 站点优先中文，回退英文
  const QString description =
      !detail.translatedContent.isEmpty() ? detail.translatedContent : detail.content;

  // 示例：优先按 examples 逐组渲染「输入/输出」（A-F7），examples 为空时回退 sampleTestCase。
  QString samplesHtml;
  if (!detail.examples.isEmpty()) {
    samplesHtml += QStringLiteral("<h4 style='margin-top:18px;color:%1;'>%2</h4>")
                       .arg(theme::text1().name(), esc(tr("示例")));
    for (int i = 0; i < detail.examples.size(); ++i) {
      const ProblemExample& ex = detail.examples.at(i);
      if (detail.examples.size() > 1) {
        samplesHtml += QStringLiteral("<p style='margin:8px 0 2px;color:%1;'>%2 %3</p>")
                           .arg(theme::text1().name(), esc(tr("示例")), QString::number(i + 1));
      }
      if (!ex.input.isEmpty()) {
        samplesHtml += QStringLiteral("<p style='margin:2px 0;color:%1;'>%2</p>")
                           .arg(theme::text1().name(), esc(tr("输入")));
        samplesHtml += preBlock(ex.input);
      }
      if (!ex.output.isEmpty()) {
        samplesHtml += QStringLiteral("<p style='margin:2px 0;color:%1;'>%2</p>")
                           .arg(theme::text1().name(), esc(tr("输出")));
        samplesHtml += preBlock(ex.output);
      }
    }
  } else if (!detail.sampleTestCase.isEmpty()) {
    samplesHtml += QStringLiteral("<h4 style='margin-top:18px;color:%1;'>%2</h4>")
                       .arg(theme::text1().name(), esc(tr("示例")));
    samplesHtml += preBlock(detail.sampleTestCase);
  }

  // C++ 代码模板
  QString snippetHtml;
  for (const auto& s : detail.codeSnippets) {
    if (s.langSlug == "cpp") {
      snippetHtml += QStringLiteral("<h4 style='margin-top:18px;color:%1;'>%2</h4>")
                         .arg(theme::text1().name(), esc(tr("C++ 模板")));
      snippetHtml += preBlock(s.code);
      break;
    }
  }

  browser_->setHtml(wrapDocument(description + samplesHtml + snippetHtml));
}

}  // namespace alg
