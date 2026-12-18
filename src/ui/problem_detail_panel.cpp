#include "ui/problem_detail_panel.h"

#include <QClipboard>
#include <QDesktopServices>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QTextBrowser>
#include <QUrl>
#include <QVBoxLayout>
#include <QVariantMap>

#include "ui/problem_detail_model.h"
#include "ui/theme_palette.h"

namespace alg {
namespace {

QString escaped(const QString& text) {
  return text.toHtmlEscaped();
}

QString preBlock(const QString& content) {
  return QStringLiteral(
             "<pre style='background:%1;color:%2;padding:10px;border:1px solid %3;'>%4</pre>")
      .arg(theme::bg2().name(), theme::text0().name(), theme::bg3().name(), escaped(content));
}

QString exampleActions(int index) {
  const QString color = theme::lineAccent().name();
  const auto link = [index, &color](const QString& action, const QString& text) {
    return QStringLiteral("<a href='algoide://%1/%2' style='color:%3;text-decoration:none;'>%4</a>")
        .arg(action, QString::number(index), color, text);
  };
  return QStringLiteral("<p>%1 &nbsp; %2 &nbsp; %3</p>")
      .arg(link(QStringLiteral("copy-example"), QObject::tr("复制输入")),
           link(QStringLiteral("fill-example"), QObject::tr("填入输入")),
           link(QStringLiteral("add-example-case"), QObject::tr("添加为用例")));
}

}  // namespace

ProblemDetailPanel::ProblemDetailPanel(QWidget* parent) : QWidget(parent) {
  setObjectName(QStringLiteral("detailPanel"));

  auto* section = new QLabel(tr("题目"), this);
  section->setObjectName(QStringLiteral("panelTitle"));
  titleLabel_ = new QLabel(this);
  titleLabel_->setObjectName(QStringLiteral("detailTitle"));
  titleLabel_->setTextFormat(Qt::PlainText);
  titleLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
  titleLabel_->setWordWrap(true);
  difficultyLabel_ = new QLabel(this);
  difficultyLabel_->setObjectName(QStringLiteral("detailDifficulty"));
  difficultyLabel_->setTextFormat(Qt::PlainText);

  auto* header = new QHBoxLayout;
  header->setContentsMargins(0, 0, 0, 0);
  header->addWidget(titleLabel_, 1);
  header->addWidget(difficultyLabel_, 0, Qt::AlignTop);

  tagsLabel_ = new QLabel(this);
  tagsLabel_->setObjectName(QStringLiteral("detailTags"));
  tagsLabel_->setTextFormat(Qt::PlainText);
  tagsLabel_->setWordWrap(true);
  tagsLabel_->hide();
  emptyHint_ = new QLabel(this);
  emptyHint_->setObjectName(QStringLiteral("detailEmptyHint"));
  emptyHint_->setWordWrap(true);

  browser_ = new QTextBrowser(this);
  browser_->setObjectName(QStringLiteral("problemDetailBrowser"));
  browser_->setFrameShape(QFrame::NoFrame);
  browser_->setOpenLinks(false);
  browser_->setOpenExternalLinks(false);
  browser_->setTextInteractionFlags(Qt::TextBrowserInteraction);

  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(12, 8, 12, 8);
  layout->addWidget(section);
  layout->addLayout(header);
  layout->addWidget(tagsLabel_);
  layout->addWidget(emptyHint_);
  layout->addWidget(browser_, 1);

  detailModel_ = new ProblemDetailModel(this);
  connect(detailModel_, &ProblemDetailModel::changed, this, &ProblemDetailPanel::render);
  connect(browser_, &QTextBrowser::anchorClicked, this, [this](const QUrl& url) {
    if (url.scheme().compare(QStringLiteral("algoide"), Qt::CaseInsensitive) != 0) {
      openExternalLink(url.toString());
      return;
    }
    bool ok = false;
    const int index = url.path().mid(1).toInt(&ok);
    if (!ok) return;
    const QString action = url.host().toLower();
    if (action == QLatin1String("copy-example"))
      copyExampleInput(index);
    else if (action == QLatin1String("fill-example"))
      fillExampleInput(index);
    else if (action == QLatin1String("add-example-case"))
      addExampleCase(index);
  });
  showEmpty();
}

void ProblemDetailPanel::render() {
  const bool hasDetail = detailModel_->hasDetail();
  titleLabel_->setText(hasDetail ? detailModel_->titleLine() : QStringLiteral("AlgoIDE"));
  difficultyLabel_->setText(hasDetail ? detailModel_->difficultyLabel() : QString());
  difficultyLabel_->setStyleSheet(
      QStringLiteral("color:%1;font-weight:600;").arg(detailModel_->difficultyColor().name()));
  const QString tags = detailModel_->tags().join(QStringLiteral("  ·  "));
  tagsLabel_->setText(tags);
  tagsLabel_->setVisible(hasDetail && !tags.isEmpty());
  tagsLabel_->setStyleSheet(QStringLiteral("color:%1;").arg(theme::text1().name()));
  emptyHint_->setVisible(!hasDetail);
  emptyHint_->setText(hasDetail ? QString() : detailModel_->emptyHint());
  emptyHint_->setStyleSheet(QStringLiteral("color:%1;font-size:15px;").arg(theme::text2().name()));
  browser_->setVisible(hasDetail);
  if (!hasDetail) {
    browser_->clear();
    return;
  }

  QString html = detailModel_->descriptionHtml();
  const QVariantList examples = detailModel_->examples();
  if (!examples.isEmpty()) {
    html += QStringLiteral("<h4 style='color:%1;'>%2</h4>").arg(theme::text1().name(), tr("示例"));
    for (int i = 0; i < examples.size(); ++i) {
      const QVariantMap row = examples.at(i).toMap();
      const QString input = row.value(QStringLiteral("input")).toString();
      const QString output = row.value(QStringLiteral("output")).toString();
      if (examples.size() > 1)
        html += QStringLiteral("<p style='color:%1;'>%2 %3</p>")
                    .arg(theme::text1().name(), tr("示例"), QString::number(i + 1));
      if (!input.isEmpty()) {
        html +=
            QStringLiteral("<p style='color:%1;'>%2</p>").arg(theme::text1().name(), tr("输入"));
        html += preBlock(input);
      }
      if (!output.isEmpty()) {
        html +=
            QStringLiteral("<p style='color:%1;'>%2</p>").arg(theme::text1().name(), tr("输出"));
        html += preBlock(output);
      }
      if (!input.trimmed().isEmpty()) html += exampleActions(i);
    }
  }
  if (!detailModel_->cppTemplate().isEmpty()) {
    html +=
        QStringLiteral("<h4 style='color:%1;'>C++ %2</h4>").arg(theme::text1().name(), tr("模板"));
    html += preBlock(detailModel_->cppTemplate());
  }
  browser_->setHtml(QStringLiteral("<html><body style='margin:0;color:%1;'>%2</body></html>")
                        .arg(theme::text0().name(), html));
}

void ProblemDetailPanel::showDetail(const ProblemDetail& detail) {
  detailModel_->setDetail(detail);
}

void ProblemDetailPanel::showEmpty() {
  detailModel_->clear();
}

void ProblemDetailPanel::refreshTheme() {
  detailModel_->refreshTheme();
}

bool ProblemDetailPanel::isSafeExternalLink(const QString& link) {
  const QUrl url(link.trimmed());
  return url.isValid() && !url.host().isEmpty() &&
         (url.scheme().compare(QStringLiteral("https"), Qt::CaseInsensitive) == 0 ||
          url.scheme().compare(QStringLiteral("http"), Qt::CaseInsensitive) == 0);
}

void ProblemDetailPanel::openExternalLink(const QString& link) {
  if (!isSafeExternalLink(link)) return;
  QDesktopServices::openUrl(QUrl(link.trimmed()));
}

void ProblemDetailPanel::copyExampleInput(int index) {
  const ProblemExample example = detailModel_->exampleAt(index);
  if (example.input.trimmed().isEmpty()) return;
  QGuiApplication::clipboard()->setText(example.input);
}

void ProblemDetailPanel::fillExampleInput(int index) {
  if (detailModel_->exampleAt(index).input.trimmed().isEmpty()) return;
  emit exampleFillRequested(index);
}

void ProblemDetailPanel::addExampleCase(int index) {
  const ProblemExample example = detailModel_->exampleAt(index);
  if (example.input.trimmed().isEmpty()) return;
  emit exampleCaseRequested(example);
}

}  // namespace alg
