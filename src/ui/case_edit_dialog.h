#pragma once

#include <QDialog>

#include "common/test_case.h"

class QLabel;
class QPlainTextEdit;

namespace alg {

// 用例编辑对话框（PRD 8.5：用户自定义用例添加、编辑）。
// 只编辑输入与期望输出；file/source 由调用方维护。
class CaseEditDialog : public QDialog {
  Q_OBJECT

 public:
  explicit CaseEditDialog(QWidget* parent = nullptr);

  // 预填现有用例（编辑模式）；留空为新增模式。
  void setCase(const TestCase& c);
  // 取回编辑结果（保留预填的 file/source）。
  TestCase resultCase() const;

 private:
  QPlainTextEdit* inputEdit_ = nullptr;
  QPlainTextEdit* outputEdit_ = nullptr;
  TestCase source_;
};

}  // namespace alg
