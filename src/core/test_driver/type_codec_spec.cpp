#include "core/test_driver/type_codec_spec.h"

#include <array>

namespace alg::test_driver {

namespace {

constexpr std::array<TypeCodecEntry, 10> kEntries = {{
    {"integer", "int"},
    {"long", "long long"},
    {"double", "double"},
    {"boolean", "bool"},
    {"string", "std::string"},
    {"integer[]", "std::vector<int>"},
    {"string[]", "std::vector<std::string>"},
    {"integer[][]", "std::vector<std::vector<int>>"},
    {"listnode", "ListNode*"},
    {"treenode", "TreeNode*"},
}};

}  // namespace

const TypeCodecEntry* TypeCodecSpec::lookup(const QString& lcType) {
  for (const auto& entry : kEntries) {
    if (QString::fromUtf8(entry.lcType) == lcType) return &entry;
  }
  return nullptr;
}

bool TypeCodecSpec::isSupported(const QString& lcType) {
  return lookup(lcType) != nullptr;
}

QStringList TypeCodecSpec::supportedTypes() {
  QStringList types;
  types.reserve(static_cast<int>(kEntries.size()));
  for (const auto& entry : kEntries) types << QString::fromUtf8(entry.lcType);
  return types;
}

}  // namespace alg::test_driver
