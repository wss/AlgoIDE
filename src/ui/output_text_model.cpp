#include "ui/output_text_model.h"

#include <utility>

namespace alg {

OutputTextModel::OutputTextModel(QString placeholder, QObject* parent)
    : QObject(parent), placeholder_(std::move(placeholder)) {}

void OutputTextModel::setText(const QString& text) {
  text_ = text;
  emit textChanged();
  emit replaced();
}

void OutputTextModel::appendText(const QString& text) {
  if (text.isEmpty()) return;
  text_ += text;
  emit textChanged();
  emit appended();
}

}  // namespace alg
