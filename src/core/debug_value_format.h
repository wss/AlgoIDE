#pragma once

#include <QString>
#include <QStringList>

namespace alg {

// 刷题向：把 GDB 吐出的 libstdc++ 内部表示识别成「看不清」，再格式化成 [1,2,3] / 1->2->null。
bool isOpaqueDebugValue(const QString& value);
bool isSimpleDebugValue(const QString& value);
int parseMiInt(const QString& value, bool* ok = nullptr);
QString compactDebugElem(const QString& value);
QString formatAlgoSequence(const QStringList& elems, int total, int shown);
QString formatListNodeChain(const QStringList& vals, bool truncated, bool endedNull);
bool isNullPtrValue(const QString& value);
bool isRefAddressValue(const QString& value);
QString peelRefAddress(const QString& value);
QString stripMiQuotes(const QString& value);
bool looksLikePairValue(const QString& value);
QString formatAssocPair(const QString& value);
QString formatAssocMap(const QStringList& entries, int total, int shown);
QString extractHexAddr(const QString& value);
QString formatStdPrinterMap(const QString& value);

}  // namespace alg
