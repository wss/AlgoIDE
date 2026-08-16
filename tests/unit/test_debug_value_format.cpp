#include <gtest/gtest.h>

#include "core/debug_value_format.h"

using alg::compactDebugElem;
using alg::formatAlgoSequence;
using alg::formatListNodeChain;
using alg::isOpaqueDebugValue;
using alg::isSimpleDebugValue;
using alg::parseMiInt;

TEST(DebugValueFormatTest, DetectsLibstdcxxDump) {
  EXPECT_TRUE(isOpaqueDebugValue(
      QStringLiteral("{<std::_Vector_base<int, std::allocator<int> >> = {_M_impl = {...}}}")));
  EXPECT_TRUE(isOpaqueDebugValue(QStringLiteral("{...}")));
  EXPECT_FALSE(isOpaqueDebugValue(QStringLiteral("9")));
  EXPECT_TRUE(isSimpleDebugValue(QStringLiteral("9")));
  EXPECT_TRUE(isSimpleDebugValue(QStringLiteral("\"ab\"")));
}

TEST(DebugValueFormatTest, ParsesSizeAndFormats) {
  bool ok = false;
  EXPECT_EQ(parseMiInt(QStringLiteral("3"), &ok), 3);
  EXPECT_TRUE(ok);
  EXPECT_EQ(parseMiInt(QStringLiteral("6u"), &ok), 6);
  EXPECT_EQ(formatAlgoSequence({QStringLiteral("2"), QStringLiteral("7"), QStringLiteral("11")}, 3, 3),
            QStringLiteral("[2, 7, 11]"));
  EXPECT_EQ(formatAlgoSequence({QStringLiteral("1"), QStringLiteral("2")}, 5, 2),
            QStringLiteral("[1, 2, … +3]"));
  EXPECT_EQ(formatListNodeChain({QStringLiteral("1"), QStringLiteral("2")}, false, true),
            QStringLiteral("1 → 2 → null"));
  EXPECT_EQ(compactDebugElem(QStringLiteral("{<std::vector>...}")), QStringLiteral("…"));
  EXPECT_EQ(alg::peelRefAddress(QStringLiteral("@0x6c3f90: 7")), QStringLiteral("7"));
  EXPECT_TRUE(alg::isRefAddressValue(QStringLiteral("@0x6c3f90")));
  EXPECT_EQ(alg::formatAssocPair(QStringLiteral("{first = 2, second = 0}")),
            QStringLiteral("2: 0"));
  EXPECT_TRUE(alg::looksLikePairValue(QStringLiteral("{first = 7, second = 1}")));
  EXPECT_EQ(alg::formatStdPrinterMap(QStringLiteral(
                "std::unordered_map with 2 elements = {\n  [7] = 1,\n  [2] = 0\n}")),
            QStringLiteral("{7: 1, 2: 0}"));
  EXPECT_EQ(alg::formatStdPrinterMap(QStringLiteral("std::unordered_map with 0 elements")),
            QStringLiteral("{}"));
}
