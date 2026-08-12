#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

// 题目领域数据结构（TDD 6.2 / 6.12.1）。全部为值类型，Provider 解析填充。

namespace alg {

struct ProblemTag {
  QString slug;
  QString name;
  QString translatedName;  // cn 站点可空
};

struct Problem {
  QString frontendId;  // "1"
  QString title;       // 英文标题
  QString titleSlug;   // 唯一标识，URL / 工作区路径用
  QString difficulty;  // easy / medium / hard（空 = 未知）
  QVector<ProblemTag> tags;

  bool isValid() const { return !titleSlug.isEmpty(); }
};

// 搜索 / 分页查询（TDD 6.2 IProblemProvider::ProblemQuery）
struct ProblemQuery {
  QString keyword;     // 题号或标题，模糊搜索
  QString difficulty;  // easy / medium / hard / 空
  QStringList tags;
  int offset = 0;
  int limit = 100;
};

struct ProblemListPage {
  int totalNum = 0;
  QVector<Problem> problems;
};

struct CodeSnippet {
  QString lang;
  QString langSlug;
  QString code;
};

struct ProblemDetail {
  QString questionId;  // 数字字符串，提交接口需要
  QString frontendId;
  QString title;
  QString titleSlug;
  QString translatedTitle;  // cn 站点可空
  QString difficulty;
  QString content;  // HTML
  QString translatedContent;
  QString sampleTestCase;  // 首组示例，TestDriver 种子
  QString metaData;        // JSON 字符串（TestDriverGenerator 关键输入，见 6.4.3）
  QVector<CodeSnippet> codeSnippets;
  QVector<ProblemTag> tags;

  bool isValid() const { return !questionId.isEmpty() && !titleSlug.isEmpty(); }
};

}  // namespace alg
