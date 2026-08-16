#pragma once

#include <QPair>
#include <QString>
#include <QStringList>
#include <QVector>

// C++ 词法表（TDD 6.13 内置插件共享）：关键字 / 类型 / 常量。
// 高亮器与补全引擎共用同一数据源，保证两边认知一致。

namespace alg::editor::cpp {

inline const QStringList& keywords() {
  static const QStringList list = {
      QStringLiteral("alignas"),     QStringLiteral("alignof"),      QStringLiteral("and"),
      QStringLiteral("and_eq"),      QStringLiteral("asm"),          QStringLiteral("bitand"),
      QStringLiteral("bitor"),       QStringLiteral("break"),        QStringLiteral("case"),
      QStringLiteral("catch"),       QStringLiteral("class"),        QStringLiteral("compl"),
      QStringLiteral("concept"),     QStringLiteral("const"),        QStringLiteral("consteval"),
      QStringLiteral("constexpr"),   QStringLiteral("constinit"),    QStringLiteral("const_cast"),
      QStringLiteral("continue"),    QStringLiteral("co_await"),     QStringLiteral("co_return"),
      QStringLiteral("co_yield"),    QStringLiteral("decltype"),     QStringLiteral("default"),
      QStringLiteral("delete"),      QStringLiteral("do"),           QStringLiteral("dynamic_cast"),
      QStringLiteral("else"),        QStringLiteral("enum"),         QStringLiteral("explicit"),
      QStringLiteral("export"),      QStringLiteral("extern"),       QStringLiteral("final"),
      QStringLiteral("for"),         QStringLiteral("friend"),       QStringLiteral("goto"),
      QStringLiteral("if"),          QStringLiteral("inline"),       QStringLiteral("mutable"),
      QStringLiteral("namespace"),   QStringLiteral("new"),          QStringLiteral("noexcept"),
      QStringLiteral("not"),         QStringLiteral("not_eq"),       QStringLiteral("operator"),
      QStringLiteral("or"),          QStringLiteral("or_eq"),        QStringLiteral("override"),
      QStringLiteral("private"),     QStringLiteral("protected"),    QStringLiteral("public"),
      QStringLiteral("register"),    QStringLiteral("reinterpret_cast"), QStringLiteral("requires"),
      QStringLiteral("return"),      QStringLiteral("sizeof"),       QStringLiteral("static"),
      QStringLiteral("static_assert"), QStringLiteral("static_cast"), QStringLiteral("struct"),
      QStringLiteral("switch"),      QStringLiteral("template"),     QStringLiteral("this"),
      QStringLiteral("thread_local"), QStringLiteral("throw"),       QStringLiteral("try"),
      QStringLiteral("typedef"),     QStringLiteral("typeid"),       QStringLiteral("typename"),
      QStringLiteral("union"),       QStringLiteral("using"),        QStringLiteral("virtual"),
      QStringLiteral("volatile"),    QStringLiteral("while"),        QStringLiteral("xor"),
      QStringLiteral("xor_eq")};
  return list;
}

inline const QStringList& types() {
  static const QStringList list = {
      // 内置类型
      QStringLiteral("bool"),     QStringLiteral("char"),     QStringLiteral("char8_t"),
      QStringLiteral("char16_t"), QStringLiteral("char32_t"), QStringLiteral("double"),
      QStringLiteral("float"),    QStringLiteral("int"),      QStringLiteral("long"),
      QStringLiteral("short"),    QStringLiteral("signed"),   QStringLiteral("unsigned"),
      QStringLiteral("void"),     QStringLiteral("wchar_t"),  QStringLiteral("auto"),
      // 标准整数类型
      QStringLiteral("size_t"),   QStringLiteral("ssize_t"),  QStringLiteral("int8_t"),
      QStringLiteral("int16_t"),  QStringLiteral("int32_t"),  QStringLiteral("int64_t"),
      QStringLiteral("uint8_t"),  QStringLiteral("uint16_t"), QStringLiteral("uint32_t"),
      QStringLiteral("uint64_t"), QStringLiteral("ptrdiff_t"),
      // 常用 STL 类
      QStringLiteral("string"),   QStringLiteral("wstring"),  QStringLiteral("vector"),
      QStringLiteral("array"),    QStringLiteral("map"),      QStringLiteral("multimap"),
      QStringLiteral("set"),      QStringLiteral("multiset"), QStringLiteral("unordered_map"),
      QStringLiteral("unordered_set"), QStringLiteral("unordered_multimap"),
      QStringLiteral("unordered_multiset"), QStringLiteral("stack"),
      QStringLiteral("queue"),    QStringLiteral("deque"),    QStringLiteral("priority_queue"),
      QStringLiteral("list"),     QStringLiteral("forward_list"), QStringLiteral("pair"),
      QStringLiteral("tuple"),    QStringLiteral("optional"), QStringLiteral("variant"),
      QStringLiteral("unique_ptr"), QStringLiteral("shared_ptr"), QStringLiteral("weak_ptr"),
      QStringLiteral("function"),
      // LeetCode 高频结构
      QStringLiteral("ListNode"), QStringLiteral("TreeNode"), QStringLiteral("Node")};
  return list;
}

inline const QStringList& constants() {
  static const QStringList list = {
      QStringLiteral("true"),      QStringLiteral("false"),    QStringLiteral("nullptr"),
      QStringLiteral("NULL"),      QStringLiteral("INF"),      QStringLiteral("INFINITY"),
      QStringLiteral("INT_MAX"),   QStringLiteral("INT_MIN"),  QStringLiteral("LONG_MAX"),
      QStringLiteral("LONG_MIN"),  QStringLiteral("LLONG_MAX"), QStringLiteral("LLONG_MIN"),
      QStringLiteral("M_PI")};
  return list;
}

// std:: 限定前缀下的常用成员（free functions / 类型别名 / 对象）
inline const QStringList& stdMembers() {
  static const QStringList list = {
      QStringLiteral("abs"),      QStringLiteral("accumulate"), QStringLiteral("adjacent_find"),
      QStringLiteral("all_of"),   QStringLiteral("any_of"),    QStringLiteral("array"),
      QStringLiteral("begin"),    QStringLiteral("binary_search"), QStringLiteral("bind"),
      QStringLiteral("cin"),      QStringLiteral("clamp"),     QStringLiteral("copy"),
      QStringLiteral("copy_if"),  QStringLiteral("count"),     QStringLiteral("count_if"),
      QStringLiteral("cout"),     QStringLiteral("deque"),     QStringLiteral("distance"),
      QStringLiteral("end"),      QStringLiteral("endl"),      QStringLiteral("equal"),
      QStringLiteral("equal_range"), QStringLiteral("fill"),   QStringLiteral("fill_n"),
      QStringLiteral("find"),     QStringLiteral("find_if"),   QStringLiteral("find_if_not"),
      QStringLiteral("for_each"), QStringLiteral("forward"),   QStringLiteral("forward_list"),
      QStringLiteral("function"), QStringLiteral("gcd"),       QStringLiteral("includes"),
      QStringLiteral("inner_product"), QStringLiteral("iota"), QStringLiteral("is_sorted"),
      QStringLiteral("lcm"),      QStringLiteral("list"),      QStringLiteral("lower_bound"),
      QStringLiteral("make_pair"), QStringLiteral("make_shared"), QStringLiteral("make_tuple"),
      QStringLiteral("make_unique"), QStringLiteral("map"),    QStringLiteral("max"),
      QStringLiteral("max_element"), QStringLiteral("merge"),  QStringLiteral("min"),
      QStringLiteral("min_element"), QStringLiteral("minmax"), QStringLiteral("minmax_element"),
      QStringLiteral("mismatch"), QStringLiteral("move"),      QStringLiteral("multimap"),
      QStringLiteral("multiset"), QStringLiteral("next_permutation"), QStringLiteral("none_of"),
      QStringLiteral("nth_element"), QStringLiteral("optional"), QStringLiteral("pair"),
      QStringLiteral("partial_sort"), QStringLiteral("partial_sum"), QStringLiteral("partition"),
      QStringLiteral("pop_heap"), QStringLiteral("prev_permutation"), QStringLiteral("priority_queue"),
      QStringLiteral("push_heap"), QStringLiteral("queue"),     QStringLiteral("remove"),
      QStringLiteral("remove_if"), QStringLiteral("replace"),   QStringLiteral("replace_if"),
      QStringLiteral("reverse"),  QStringLiteral("rotate"),     QStringLiteral("sample"),
      QStringLiteral("search"),   QStringLiteral("set"),        QStringLiteral("set_difference"),
      QStringLiteral("set_intersection"), QStringLiteral("set_symmetric_difference"),
      QStringLiteral("set_union"), QStringLiteral("shared_ptr"), QStringLiteral("sort"),
      QStringLiteral("sort_heap"), QStringLiteral("stable_partition"), QStringLiteral("stable_sort"),
      QStringLiteral("stack"),    QStringLiteral("stoi"),       QStringLiteral("stol"),
      QStringLiteral("stoll"),    QStringLiteral("stod"),       QStringLiteral("stof"),
      QStringLiteral("stold"),    QStringLiteral("string"),     QStringLiteral("stringstream"),
      QStringLiteral("swap"),     QStringLiteral("tie"),        QStringLiteral("to_string"),
      QStringLiteral("to_wstring"), QStringLiteral("transform"), QStringLiteral("tuple"),
      QStringLiteral("unique"),   QStringLiteral("unique_copy"), QStringLiteral("unique_ptr"),
      QStringLiteral("unordered_map"), QStringLiteral("unordered_set"),
      QStringLiteral("upper_bound"), QStringLiteral("vector"),  QStringLiteral("wstring"),
      QStringLiteral("ostringstream"), QStringLiteral("istringstream"),
      QStringLiteral("hash"),     QStringLiteral("bitset")};
  return list;
}

// 容器成员（. 访问时）
inline const QStringList& containerMembers() {
  static const QStringList list = {
      QStringLiteral("append"),    QStringLiteral("assign"),     QStringLiteral("at"),
      QStringLiteral("back"),      QStringLiteral("begin"),      QStringLiteral("bucket"),
      QStringLiteral("bucket_count"), QStringLiteral("bucket_size"), QStringLiteral("c_str"),
      QStringLiteral("capacity"),  QStringLiteral("cbegin"),     QStringLiteral("cend"),
      QStringLiteral("clear"),     QStringLiteral("compare"),    QStringLiteral("contains"),
      QStringLiteral("copy"),      QStringLiteral("count"),      QStringLiteral("crbegin"),
      QStringLiteral("crend"),     QStringLiteral("data"),       QStringLiteral("emplace"),
      QStringLiteral("emplace_hint"), QStringLiteral("empty"),   QStringLiteral("end"),
      QStringLiteral("ends_with"), QStringLiteral("equal_range"), QStringLiteral("erase"),
      QStringLiteral("extract"),   QStringLiteral("find"),       QStringLiteral("find_first_not_of"),
      QStringLiteral("find_first_of"), QStringLiteral("find_last_not_of"),
      QStringLiteral("find_last_of"), QStringLiteral("front"),   QStringLiteral("hash_function"),
      QStringLiteral("insert"),    QStringLiteral("insert_or_assign"), QStringLiteral("key_comp"),
      QStringLiteral("key_eq"),    QStringLiteral("length"),     QStringLiteral("load_factor"),
      QStringLiteral("lower_bound"), QStringLiteral("max_load_factor"), QStringLiteral("max_size"),
      QStringLiteral("merge"),     QStringLiteral("pop"),        QStringLiteral("pop_back"),
      QStringLiteral("pop_front"), QStringLiteral("push"),       QStringLiteral("push_back"),
      QStringLiteral("push_front"), QStringLiteral("rbegin"),    QStringLiteral("rehash"),
      QStringLiteral("rend"),      QStringLiteral("replace"),    QStringLiteral("reserve"),
      QStringLiteral("resize"),    QStringLiteral("rfind"),      QStringLiteral("shrink_to_fit"),
      QStringLiteral("size"),      QStringLiteral("sort"),       QStringLiteral("starts_with"),
      QStringLiteral("substr"),    QStringLiteral("swap"),       QStringLiteral("top"),
      QStringLiteral("try_emplace"), QStringLiteral("upper_bound"), QStringLiteral("value_comp")};
  return list;
}

// LeetCode 高频结构成员（-> 访问时，检测到 ListNode/TreeNode/Node 时启用）
inline const QStringList& lcMembers() {
  static const QStringList list = {
      QStringLiteral("children"), QStringLiteral("left"),   QStringLiteral("neighbors"),
      QStringLiteral("next"),     QStringLiteral("prev"),   QStringLiteral("random"),
      QStringLiteral("right"),    QStringLiteral("val")};
  return list;
}

// 常用 C/C++ 库函数（全局作用域，无需 std:: 前缀），detail = 所属头文件。
inline const QVector<QPair<QString, QString>>& libraryFunctions() {
  static const QVector<QPair<QString, QString>> list = {
      // <cmath>
      {QStringLiteral("abs"), QStringLiteral("<cmath>")},
      {QStringLiteral("fabs"), QStringLiteral("<cmath>")},
      {QStringLiteral("sqrt"), QStringLiteral("<cmath>")},
      {QStringLiteral("pow"), QStringLiteral("<cmath>")},
      {QStringLiteral("exp"), QStringLiteral("<cmath>")},
      {QStringLiteral("log"), QStringLiteral("<cmath>")},
      {QStringLiteral("log2"), QStringLiteral("<cmath>")},
      {QStringLiteral("log10"), QStringLiteral("<cmath>")},
      {QStringLiteral("floor"), QStringLiteral("<cmath>")},
      {QStringLiteral("ceil"), QStringLiteral("<cmath>")},
      {QStringLiteral("round"), QStringLiteral("<cmath>")},
      {QStringLiteral("trunc"), QStringLiteral("<cmath>")},
      {QStringLiteral("fmod"), QStringLiteral("<cmath>")},
      {QStringLiteral("sin"), QStringLiteral("<cmath>")},
      {QStringLiteral("cos"), QStringLiteral("<cmath>")},
      {QStringLiteral("tan"), QStringLiteral("<cmath>")},
      {QStringLiteral("asin"), QStringLiteral("<cmath>")},
      {QStringLiteral("acos"), QStringLiteral("<cmath>")},
      {QStringLiteral("atan"), QStringLiteral("<cmath>")},
      {QStringLiteral("atan2"), QStringLiteral("<cmath>")},
      {QStringLiteral("hypot"), QStringLiteral("<cmath>")},
      {QStringLiteral("cbrt"), QStringLiteral("<cmath>")},
      {QStringLiteral("isnan"), QStringLiteral("<cmath>")},
      {QStringLiteral("isinf"), QStringLiteral("<cmath>")},
      // <cstring>
      {QStringLiteral("memset"), QStringLiteral("<cstring>")},
      {QStringLiteral("memcpy"), QStringLiteral("<cstring>")},
      {QStringLiteral("memmove"), QStringLiteral("<cstring>")},
      {QStringLiteral("memcmp"), QStringLiteral("<cstring>")},
      {QStringLiteral("strlen"), QStringLiteral("<cstring>")},
      {QStringLiteral("strcmp"), QStringLiteral("<cstring>")},
      {QStringLiteral("strncmp"), QStringLiteral("<cstring>")},
      {QStringLiteral("strcpy"), QStringLiteral("<cstring>")},
      {QStringLiteral("strncpy"), QStringLiteral("<cstring>")},
      {QStringLiteral("strcat"), QStringLiteral("<cstring>")},
      {QStringLiteral("strchr"), QStringLiteral("<cstring>")},
      {QStringLiteral("strstr"), QStringLiteral("<cstring>")},
      // <cstdio>
      {QStringLiteral("printf"), QStringLiteral("<cstdio>")},
      {QStringLiteral("scanf"), QStringLiteral("<cstdio>")},
      {QStringLiteral("fprintf"), QStringLiteral("<cstdio>")},
      {QStringLiteral("sprintf"), QStringLiteral("<cstdio>")},
      {QStringLiteral("snprintf"), QStringLiteral("<cstdio>")},
      {QStringLiteral("sscanf"), QStringLiteral("<cstdio>")},
      {QStringLiteral("fgets"), QStringLiteral("<cstdio>")},
      {QStringLiteral("fopen"), QStringLiteral("<cstdio>")},
      {QStringLiteral("fclose"), QStringLiteral("<cstdio>")},
      {QStringLiteral("getchar"), QStringLiteral("<cstdio>")},
      {QStringLiteral("putchar"), QStringLiteral("<cstdio>")},
      // <cstdlib>
      {QStringLiteral("atoi"), QStringLiteral("<cstdlib>")},
      {QStringLiteral("atol"), QStringLiteral("<cstdlib>")},
      {QStringLiteral("atoll"), QStringLiteral("<cstdlib>")},
      {QStringLiteral("atof"), QStringLiteral("<cstdlib>")},
      {QStringLiteral("strtol"), QStringLiteral("<cstdlib>")},
      {QStringLiteral("strtoll"), QStringLiteral("<cstdlib>")},
      {QStringLiteral("strtod"), QStringLiteral("<cstdlib>")},
      {QStringLiteral("rand"), QStringLiteral("<cstdlib>")},
      {QStringLiteral("srand"), QStringLiteral("<cstdlib>")},
      {QStringLiteral("qsort"), QStringLiteral("<cstdlib>")},
      {QStringLiteral("bsearch"), QStringLiteral("<cstdlib>")},
      {QStringLiteral("exit"), QStringLiteral("<cstdlib>")},
      {QStringLiteral("malloc"), QStringLiteral("<cstdlib>")},
      {QStringLiteral("calloc"), QStringLiteral("<cstdlib>")},
      {QStringLiteral("realloc"), QStringLiteral("<cstdlib>")},
      {QStringLiteral("free"), QStringLiteral("<cstdlib>")},
      // <algorithm> 全局（不写 std:: 时也提示）
      {QStringLiteral("sort"), QStringLiteral("<algorithm>")},
      {QStringLiteral("stable_sort"), QStringLiteral("<algorithm>")},
      {QStringLiteral("reverse"), QStringLiteral("<algorithm>")},
      {QStringLiteral("rotate"), QStringLiteral("<algorithm>")},
      {QStringLiteral("lower_bound"), QStringLiteral("<algorithm>")},
      {QStringLiteral("upper_bound"), QStringLiteral("<algorithm>")},
      {QStringLiteral("binary_search"), QStringLiteral("<algorithm>")},
      {QStringLiteral("min"), QStringLiteral("<algorithm>")},
      {QStringLiteral("max"), QStringLiteral("<algorithm>")},
      {QStringLiteral("min_element"), QStringLiteral("<algorithm>")},
      {QStringLiteral("max_element"), QStringLiteral("<algorithm>")},
      {QStringLiteral("swap"), QStringLiteral("<algorithm>")},
      {QStringLiteral("fill"), QStringLiteral("<algorithm>")},
      {QStringLiteral("find"), QStringLiteral("<algorithm>")},
      {QStringLiteral("count"), QStringLiteral("<algorithm>")},
      {QStringLiteral("unique"), QStringLiteral("<algorithm>")},
      {QStringLiteral("next_permutation"), QStringLiteral("<algorithm>")},
      {QStringLiteral("prev_permutation"), QStringLiteral("<algorithm>")},
      {QStringLiteral("merge"), QStringLiteral("<algorithm>")},
      {QStringLiteral("nth_element"), QStringLiteral("<algorithm>")},
      // <numeric>
      {QStringLiteral("accumulate"), QStringLiteral("<numeric>")},
      {QStringLiteral("iota"), QStringLiteral("<numeric>")},
      {QStringLiteral("gcd"), QStringLiteral("<numeric>")},
      {QStringLiteral("lcm"), QStringLiteral("<numeric>")},
      {QStringLiteral("partial_sum"), QStringLiteral("<numeric>")},
      {QStringLiteral("inner_product"), QStringLiteral("<numeric>")},
  };
  return list;
}

// 代码片段定义（neovim 风格）：模板中 $0 标记接受后的光标位置（引擎计算偏移并移除）。
struct SnippetDef {
  QString trigger;  // 触发前缀（display 文本）
  QString text;     // 插入模板（可含 \n 与 $0）
  QString detail;   // 菜单说明
};

inline const QVector<SnippetDef>& snippets() {
  static const QVector<SnippetDef> list = {
      {QStringLiteral("fori"),
       QStringLiteral("for (int i = 0; i < n; ++i) {\n    $0\n}"),
       QStringLiteral("for 循环（i 从 0 到 n-1）")},
      {QStringLiteral("forr"),
       QStringLiteral("for (const auto& x : xs) {\n    $0\n}"),
       QStringLiteral("范围 for 循环")},
      {QStringLiteral("ifs"),
       QStringLiteral("if (cond) {\n    $0\n}"),
       QStringLiteral("if 语句块")},
      {QStringLiteral("while"),
       QStringLiteral("while (cond) {\n    $0\n}"),
       QStringLiteral("while 循环块")},
      {QStringLiteral("main"),
       QStringLiteral("int main() {\n    $0\n    return 0;\n}"),
       QStringLiteral("main 函数模板")},
      {QStringLiteral("classs"),
       QStringLiteral("class Solution {\npublic:\n    $0\n};"),
       QStringLiteral("LeetCode Solution 类模板")},
      {QStringLiteral("lnode"),
       QStringLiteral(
           "struct ListNode {\n"
           "    int val;\n"
           "    ListNode* next;\n"
           "    ListNode() : val(0), next(nullptr) {}\n"
           "    ListNode(int x) : val(x), next(nullptr) {}\n"
           "    ListNode(int x, ListNode* next) : val(x), next(next) {}\n"
           "};\n$0"),
       QStringLiteral("ListNode 链表节点（LeetCode）")},
      {QStringLiteral("tnode"),
       QStringLiteral(
           "struct TreeNode {\n"
           "    int val;\n"
           "    TreeNode* left;\n"
           "    TreeNode* right;\n"
           "    TreeNode() : val(0), left(nullptr), right(nullptr) {}\n"
           "    TreeNode(int x) : val(x), left(nullptr), right(nullptr) {}\n"
           "    TreeNode(int x, TreeNode* left, TreeNode* right) : val(x), left(left), "
           "right(right) {}\n"
           "};\n$0"),
       QStringLiteral("TreeNode 二叉树节点（LeetCode）")},
      {QStringLiteral("sortv"),
       QStringLiteral("sort(v.begin(), v.end());"),
       QStringLiteral("vector 升序排序")},
      {QStringLiteral("dbg"),
       QStringLiteral("std::cerr << $0 << std::endl;"),
       QStringLiteral("调试打印（stderr）")},
      {QStringLiteral("twoptr"),
       QStringLiteral("int l = 0, r = n - 1;\nwhile (l < r) {\n    $0\n}"),
       QStringLiteral("双指针模板")},
      {QStringLiteral("lambda"),
       QStringLiteral("[&]($0) {\n    \n}"),
       QStringLiteral("lambda 表达式")},
  };
  return list;
}

}  // namespace alg::editor::cpp
