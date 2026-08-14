#pragma once

#include <QString>
#include <QStringList>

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
      QStringLiteral("abs"),      QStringLiteral("accumulate"), QStringLiteral("array"),
      QStringLiteral("begin"),    QStringLiteral("bind"),      QStringLiteral("cin"),
      QStringLiteral("cout"),     QStringLiteral("deque"),     QStringLiteral("end"),
      QStringLiteral("endl"),     QStringLiteral("fill"),      QStringLiteral("find"),
      QStringLiteral("forward_list"), QStringLiteral("function"), QStringLiteral("gcd"),
      QStringLiteral("iota"),     QStringLiteral("list"),      QStringLiteral("lower_bound"),
      QStringLiteral("make_pair"), QStringLiteral("make_shared"), QStringLiteral("make_tuple"),
      QStringLiteral("make_unique"), QStringLiteral("map"),    QStringLiteral("max"),
      QStringLiteral("max_element"), QStringLiteral("min"),    QStringLiteral("min_element"),
      QStringLiteral("minmax"),   QStringLiteral("move"),      QStringLiteral("multimap"),
      QStringLiteral("multiset"), QStringLiteral("optional"),  QStringLiteral("pair"),
      QStringLiteral("priority_queue"), QStringLiteral("queue"), QStringLiteral("reverse"),
      QStringLiteral("set"),      QStringLiteral("shared_ptr"), QStringLiteral("sort"),
      QStringLiteral("stable_sort"), QStringLiteral("stack"),   QStringLiteral("string"),
      QStringLiteral("stringstream"), QStringLiteral("swap"),   QStringLiteral("tie"),
      QStringLiteral("to_string"), QStringLiteral("tuple"),    QStringLiteral("unique"),
      QStringLiteral("unique_ptr"), QStringLiteral("unordered_map"),
      QStringLiteral("unordered_set"), QStringLiteral("upper_bound"),
      QStringLiteral("vector"),   QStringLiteral("wstring")};
  return list;
}

// 容器成员（. 访问时）
inline const QStringList& containerMembers() {
  static const QStringList list = {
      QStringLiteral("at"),        QStringLiteral("back"),      QStringLiteral("begin"),
      QStringLiteral("capacity"),  QStringLiteral("cbegin"),    QStringLiteral("cend"),
      QStringLiteral("clear"),     QStringLiteral("count"),     QStringLiteral("crbegin"),
      QStringLiteral("crend"),     QStringLiteral("data"),      QStringLiteral("empty"),
      QStringLiteral("end"),       QStringLiteral("erase"),     QStringLiteral("find"),
      QStringLiteral("front"),     QStringLiteral("insert"),    QStringLiteral("lower_bound"),
      QStringLiteral("max_size"),  QStringLiteral("pop"),       QStringLiteral("pop_back"),
      QStringLiteral("pop_front"), QStringLiteral("push"),      QStringLiteral("push_back"),
      QStringLiteral("push_front"), QStringLiteral("rbegin"),   QStringLiteral("rend"),
      QStringLiteral("reserve"),   QStringLiteral("resize"),    QStringLiteral("rfind"),
      QStringLiteral("shrink_to_fit"), QStringLiteral("size"),  QStringLiteral("sort"),
      QStringLiteral("substr"),    QStringLiteral("swap"),      QStringLiteral("top"),
      QStringLiteral("upper_bound")};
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

}  // namespace alg::editor::cpp
