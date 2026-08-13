#pragma once

// AlgoIDE 本地测试驱动运行时（TDD 6.4.4）。
// 随安装包分发；用户代码按 C++17 编译，不依赖 Qt。
// 类型扩展方式：新增 parse/print 实现 + TypeCodecSpec 注册表登记一行。

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <queue>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace lc {

// ---------- 链表 / 树节点 ----------
struct ListNode {
  int val;
  ListNode* next;
  explicit ListNode(int v) : val(v), next(nullptr) {}
};

struct TreeNode {
  int val;
  TreeNode* left;
  TreeNode* right;
  explicit TreeNode(int v) : val(v), left(nullptr), right(nullptr) {}
};

// ---------- 内部工具 ----------
namespace detail {

inline std::string trim(std::string_view s) {
  size_t begin = 0;
  while (begin < s.size() &&
         (s[begin] == ' ' || s[begin] == '\t' || s[begin] == '\r' || s[begin] == '\n'))
    ++begin;
  size_t end = s.size();
  while (end > begin &&
         (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n'))
    --end;
  return std::string(s.substr(begin, end - begin));
}

// 按顶层逗号切分（忽略 [] / {} 与引号内部）。
inline std::vector<std::string> splitTopLevel(std::string_view text) {
  std::vector<std::string> parts;
  int depth = 0;
  bool inString = false;
  std::string current;
  for (char ch : text) {
    if (ch == '"') inString = !inString;
    if (!inString) {
      if (ch == '[' || ch == '{') {
        ++depth;
      } else if (ch == ']' || ch == '}') {
        --depth;
      } else if (ch == ',' && depth == 0) {
        parts.push_back(trim(current));
        current.clear();
        continue;
      }
    }
    current += ch;
  }
  if (!trim(current).empty()) parts.push_back(trim(current));
  return parts;
}

inline std::string unquote(std::string_view s) {
  std::string value = trim(s);
  if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
    value = value.substr(1, value.size() - 2);
  std::string out;
  out.reserve(value.size());
  for (size_t i = 0; i < value.size(); ++i) {
    if (value[i] == '\\' && i + 1 < value.size()) {
      const char next = value[++i];
      out += (next == 'n')    ? '\n'
             : (next == 't')  ? '\t'
             : (next == '"')  ? '"'
             : (next == '\\') ? '\\'
                              : next;
    } else {
      out += value[i];
    }
  }
  return out;
}

}  // namespace detail

// ---------- parse<T>（if constexpr 单模板分发，避免重载歧义） ----------
namespace detail {

template <typename T>
struct is_vector : std::false_type {};

template <typename T>
struct is_vector<std::vector<T>> : std::true_type {};

template <typename T, typename = void>
struct dependent_false : std::false_type {};

}  // namespace detail

template <typename T>
T parse(std::string_view text) {
  if constexpr (std::is_same_v<T, int>) {
    return std::stoi(detail::trim(text));
  } else if constexpr (std::is_same_v<T, long long>) {
    return std::stoll(detail::trim(text));
  } else if constexpr (std::is_same_v<T, double>) {
    return std::stod(detail::trim(text));
  } else if constexpr (std::is_same_v<T, bool>) {
    const std::string value = detail::trim(text);
    return value == "true" || value == "1";
  } else if constexpr (std::is_same_v<T, std::string>) {
    return detail::unquote(text);
  } else if constexpr (detail::is_vector<T>::value) {
    std::string inner = detail::trim(text);
    if (inner.size() >= 2 && inner.front() == '[' && inner.back() == ']')
      inner = inner.substr(1, inner.size() - 2);
    const auto parts = detail::splitTopLevel(inner);
    T out;
    out.reserve(parts.size());
    for (const auto& part : parts) out.push_back(parse<typename T::value_type>(part));
    return out;
  } else if constexpr (std::is_same_v<T, ListNode*>) {
    std::string inner = detail::trim(text);
    if (inner.size() >= 2 && inner.front() == '[' && inner.back() == ']')
      inner = inner.substr(1, inner.size() - 2);
    const auto parts = detail::splitTopLevel(inner);
    ListNode head(0);
    ListNode* tail = &head;
    for (const auto& part : parts) {
      tail->next = new ListNode(std::stoi(detail::trim(part)));
      tail = tail->next;
    }
    return head.next;
  } else if constexpr (std::is_same_v<T, TreeNode*>) {
    const std::vector<std::string> values = parse<std::vector<std::string>>(text);
    if (values.empty() || values.front() == "null") return nullptr;
    auto* root = new TreeNode(std::stoi(values.front()));
    std::queue<TreeNode*> queue;
    queue.push(root);
    size_t index = 1;
    while (!queue.empty() && index < values.size()) {
      TreeNode* node = queue.front();
      queue.pop();
      if (index < values.size() && values[index] != "null") {
        node->left = new TreeNode(std::stoi(values[index]));
        queue.push(node->left);
      }
      ++index;
      if (index < values.size() && values[index] != "null") {
        node->right = new TreeNode(std::stoi(values[index]));
        queue.push(node->right);
      }
      ++index;
    }
    return root;
  } else {
    static_assert(detail::dependent_false<T>::value, "lc::parse: unsupported type");
  }
}

// ---------- print(value)（if constexpr 单模板分发） ----------
template <typename T>
void print(const T& value) {
  if constexpr (std::is_same_v<T, int>) {
    std::cout << value;
  } else if constexpr (std::is_same_v<T, long long>) {
    std::cout << value;
  } else if constexpr (std::is_same_v<T, double>) {
    std::cout << value;
  } else if constexpr (std::is_same_v<T, bool>) {
    std::cout << (value ? "true" : "false");
  } else if constexpr (std::is_same_v<T, std::string>) {
    std::cout << '"' << value << '"';
  } else if constexpr (detail::is_vector<T>::value) {
    std::cout << '[';
    for (size_t i = 0; i < value.size(); ++i) {
      if (i > 0) std::cout << ',';
      print(value[i]);
    }
    std::cout << ']';
  } else if constexpr (std::is_same_v<T, ListNode*>) {
    std::cout << '[';
    bool first = true;
    for (ListNode* node = value; node; node = node->next) {
      if (!first) std::cout << ',';
      std::cout << node->val;
      first = false;
    }
    std::cout << ']';
  } else if constexpr (std::is_same_v<T, TreeNode*>) {
    if (!value) {
      std::cout << "[]";
      return;
    }
    std::vector<std::string> values;
    std::queue<TreeNode*> queue;
    queue.push(value);
    while (!queue.empty()) {
      TreeNode* node = queue.front();
      queue.pop();
      if (!node) {
        values.push_back("null");
        continue;
      }
      values.push_back(std::to_string(node->val));
      queue.push(node->left);
      queue.push(node->right);
    }
    while (!values.empty() && values.back() == "null") values.pop_back();
    std::cout << '[';
    for (size_t i = 0; i < values.size(); ++i) {
      if (i > 0) std::cout << ',';
      std::cout << values[i];
    }
    std::cout << ']';
  } else {
    static_assert(detail::dependent_false<T>::value, "lc::print: unsupported type");
  }
}

// ---------- CaseReader ----------
struct Case {
  // 按参数名取值；用例文件无 "name =" 时按签名顺序匹配。
  std::string value(const std::string& name) const {
    if (!names.empty()) {
      for (size_t i = 0; i < names.size(); ++i)
        if (names[i] == name) return values[i];
      throw std::runtime_error("unknown param: " + name);
    }
    for (size_t i = 0; i < paramNames.size(); ++i)
      if (paramNames[i] == name && i < values.size()) return values[i];
    throw std::runtime_error("param out of range: " + name);
  }

 private:
  friend class CaseReader;
  std::vector<std::string> names;
  std::vector<std::string> values;
  std::vector<std::string> paramNames;
};

class CaseReader {
 public:
  explicit CaseReader(const std::string& dir, std::vector<std::string> paramNames = {})
      : paramNames_(std::move(paramNames)) {
    namespace fs = std::filesystem;
    if (!fs::is_directory(dir)) return;
    for (const auto& entry : fs::directory_iterator(dir)) {
      if (entry.path().extension() == ".in") files_.push_back(entry.path().string());
    }
    std::sort(files_.begin(), files_.end());
  }

  // 从输入流读取一组用例（TDD 6.4.2 单用例模式 --case：stdin 管道）。
  // 行格式与 tests/case_XXX.in 一致："参数名 = 值"，无 "=" 时按签名顺序取值。
  static Case readFromStream(std::istream& in, const std::vector<std::string>& paramNames) {
    Case c;
    c.paramNames = paramNames;
    std::string line;
    while (std::getline(in, line)) {
      const std::string trimmed = detail::trim(line);
      if (trimmed.empty()) continue;
      const size_t eq = trimmed.find('=');
      if (eq != std::string::npos) {
        c.names.push_back(detail::trim(trimmed.substr(0, eq)));
        c.values.push_back(detail::trim(trimmed.substr(eq + 1)));
      } else {
        c.values.push_back(trimmed);
      }
    }
    return c;
  }

  std::optional<Case> next() {
    if (index_ >= files_.size()) return std::nullopt;
    std::ifstream in(files_[index_++]);
    return readFromStream(in, paramNames_);
  }

 private:
  std::vector<std::string> paramNames_;
  std::vector<std::string> files_;
  size_t index_ = 0;
};

}  // namespace lc
