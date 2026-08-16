#include "core/debugger_service.h"

#include <memory>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QMetaType>
#include <QStringList>
#include <QVector>

#include "core/debug_value_format.h"
#include "core/gdb_mi.h"
#include "core/gdb_mi_session.h"
#include "core/toolchain_manager.h"
#include "infra/log_service.h"

namespace alg {

DebuggerService::DebuggerService(ToolchainManager* toolchain, QObject* parent)
    : QObject(parent), toolchain_(toolchain) {
  qRegisterMetaType<alg::DebugFrame>();
  qRegisterMetaType<alg::DebugVar>();
  qRegisterMetaType<QVector<alg::DebugFrame>>();
  qRegisterMetaType<QVector<alg::DebugVar>>();
}

void DebuggerService::setState(DebugState s) {
  if (state_ == s) return;
  state_ = s;
  emit stateChanged(s);
}

bool DebuggerService::guard() {
  return session_ && session_->isRunning() &&
         (state_ == DebugState::Running || state_ == DebugState::Stopped ||
          state_ == DebugState::Starting);
}

void DebuggerService::start(const QString& workspaceDir, const QString& exePath,
                            const QSet<int>& lines, const QByteArray& stdinData) {
  stop();
  if (!toolchain_ || toolchain_->debuggerPath().isEmpty()) {
    emit failed(QStringLiteral("未找到 gdb.exe，请确认 MinGW 工具链完整"));
    return;
  }
  if (!QFileInfo::exists(exePath)) {
    emit failed(QStringLiteral("调试程序不存在，请先成功编译"));
    return;
  }
  workspaceDir_ = workspaceDir;
  stdinData_ = stdinData;
  pendingBreaks_ = lines;
  QDir().mkpath(workspaceDir_ + QStringLiteral("/build"));
  QFile inFile(workspaceDir_ + QStringLiteral("/build/debug_stdin.txt"));
  if (inFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    inFile.write(stdinData_);
    if (!stdinData_.endsWith('\n')) inFile.write("\n");
    inFile.close();
  }
  const int gen = ++generation_;
  session_ = new GdbMiSession(this);
  connect(session_, &GdbMiSession::failed, this, [this, gen](const QString& msg) {
    if (gen != generation_) return;
    emit failed(msg);
    stop();
  });
  connect(session_, &GdbMiSession::gdbExited, this, [this, gen](int) {
    if (gen != generation_) return;
    setState(DebugState::Idle);
    emit sessionEnded();
  });
  connect(session_, &GdbMiSession::ready, this, [this, gen]() {
    if (gen != generation_) return;
    onGdbReady();
  });
  connect(session_, &GdbMiSession::stopped, this, [this, gen](const QString& raw) {
    if (gen != generation_) return;
    onStopped(raw);
  });
  connect(session_, &GdbMiSession::targetOutput, this, [this, gen](const QString& text) {
    if (gen != generation_) return;
    emit inferiorOutput(text);
  });
  setState(DebugState::Starting);
  session_->start(toolchain_->debuggerPath(), exePath, workspaceDir);
}

void DebuggerService::onGdbReady() {
  session_->send(QStringLiteral("-gdb-set pagination off"), [this](bool, const QString&) {
    session_->send(QStringLiteral("-gdb-set confirm off"), [this](bool, const QString&) {
      session_->send(QStringLiteral("-gdb-set stop-on-solib-events off"),
                     [this](bool, const QString&) {
                       session_->send(QStringLiteral("-enable-pretty-printing"),
                                      [this](bool, const QString&) {
                                        session_->send(
                                            QStringLiteral("-gdb-set print elements 24"),
                                            [this](bool, const QString&) {
                                              session_->send(
                                                  QStringLiteral("-gdb-set print pretty on"),
                                                  [this](bool, const QString&) {
                                                    session_->send(
                                                        QStringLiteral("-gdb-set print address on"),
                                                        [this](bool, const QString&) {
                                                          const QString py = stdcxxPrintersDir();
                                                          if (py.isEmpty()) {
                                                            insertBreaksThenRun();
                                                            return;
                                                          }
                                                          const QString load = QStringLiteral(
                                                              "-interpreter-exec console \"python import sys; "
                                                              "sys.path.insert(0, r'%1'); "
                                                              "from libstdcxx.v6.printers import register_libstdcxx_printers; "
                                                              "register_libstdcxx_printers(None)\"")
                                                                                  .arg(py);
                                                          session_->send(load, [this](bool ok, const QString& payload) {
                                                            if (!ok)
                                                              LOG_WARN("libstdc++ pretty printers: {}",
                                                                       payload.toStdString());
                                                            else
                                                              LOG_INFO("loaded libstdc++ pretty printers from {}",
                                                                       stdcxxPrintersDir().toStdString());
                                                            insertBreaksThenRun();
                                                          });
                                                        });
                                                  });
                                            });
                                      });
                     });
    });
  });
}

void DebuggerService::insertBreaksThenRun() {
  const QList<int> lines = pendingBreaks_.values();
  if (lines.isEmpty()) {
    execRun();
    return;
  }
  breaksLeft_ = lines.size();
  for (int line : lines) {
    const QString cmd = QStringLiteral("-break-insert solution.cpp:%1").arg(line);
    session_->send(cmd, [this](bool ok, const QString& payload) {
      if (!ok) LOG_WARN("break-insert failed: {}", payload.toStdString());
      --breaksLeft_;
      if (breaksLeft_ <= 0) execRun();
    });
  }
}

void DebuggerService::execRun() {
  const QString cmd =
      QStringLiteral("-interpreter-exec console \"run < build/debug_stdin.txt\"");
  session_->send(cmd, [this](bool ok, const QString& payload) {
    if (!ok) {
      LOG_WARN("run with stdin redirect failed: {}", payload.toStdString());
      session_->send(QStringLiteral("-exec-run"), [this](bool, const QString&) {
        if (state_ == DebugState::Starting) setState(DebugState::Running);
      });
      return;
    }
    if (state_ == DebugState::Starting) setState(DebugState::Running);
  });
}

void DebuggerService::onStopped(const QString& raw) {
  MiStopped st;
  parseMiStopped(raw, &st);
  LOG_INFO("gdb stopped: reason={} file={} line={}", st.reason.toStdString(),
           st.file.toStdString(), st.line);
  if (st.reason.startsWith(QLatin1String("exited"))) {
    setState(DebugState::Stopped);
    emit stoppedAt(st.file, st.line, st.reason);
    stop();
    return;
  }
  const bool userStop = st.reason == QLatin1String("breakpoint-hit") ||
                        st.reason == QLatin1String("end-stepping-range") ||
                        st.reason == QLatin1String("function-finished") ||
                        st.reason == QLatin1String("signal-received") ||
                        st.reason == QLatin1String("location-reached") ||
                        st.reason == QLatin1String("watchpoint-trigger") ||
                        st.file.contains(QLatin1String("solution.cpp")) ||
                        st.file.contains(QLatin1String("main.cpp"));
  if (!userStop) {
    session_->send(QStringLiteral("-exec-continue"));
    return;
  }
  setState(DebugState::Stopped);
  emit stoppedAt(st.file, st.line, st.reason);
  refreshStoppedViews();
}

void DebuggerService::refreshStoppedViews() {
  if (!guard()) return;
  session_->send(QStringLiteral("-stack-list-frames"), [this](bool ok, const QString& payload) {
    if (!ok) {
      LOG_WARN("stack-list-frames failed: {}", payload.toStdString());
      return;
    }
    const auto frames = parseMiStack(payload);
    LOG_INFO("debug stack frames={}", frames.size());
    emit stackChanged(frames);
  });
  session_->send(QStringLiteral("-stack-list-variables --simple-values"),
                 [this](bool ok, const QString& payload) {
                   if (!ok) {
                     LOG_WARN("stack-list-variables failed: {}", payload.toStdString());
                     return;
                   }
                   emitPrettyVars(parseMiVariables(payload), false);
                 });
  evalWatches();
}

void DebuggerService::evalWatches() {
  if (watches_.isEmpty()) {
    emit watchesChanged({});
    return;
  }
  auto results = std::make_shared<QVector<DebugVar>>();
  results->resize(watches_.size());
  auto remaining = std::make_shared<int>(watches_.size());
  const int gen = generation_;
  for (int i = 0; i < watches_.size(); ++i) {
    const QString expr = watches_[i];
    evalExpr(expr, gen, [this, results, remaining, i, expr, gen](bool ok, const QString& value) {
      if (gen != generation_) return;
      DebugVar v;
      v.name = expr;
      if (!ok) {
        v.value = QStringLiteral("<无法求值>");
        (*results)[i] = v;
        if (--(*remaining) == 0) emitPrettyVars(*results, true);
        return;
      }
      v.value = value;
      (*results)[i] = v;
      if (--(*remaining) == 0) emitPrettyVars(*results, true);
    });
  }
}

void DebuggerService::evalExpr(const QString& expr, int gen,
                               std::function<void(bool ok, QString value)> done) {
  if (!session_ || gen != generation_) {
    if (done) done(false, {});
    return;
  }
  QString escaped = expr;
  escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
  escaped.replace(QLatin1Char('"'), QStringLiteral("\\\""));
  session_->send(QStringLiteral("-data-evaluate-expression \"%1\"").arg(escaped),
                 [this, gen, done](bool ok, const QString& payload) {
                   if (gen != generation_) return;
                   if (done) done(ok, ok ? miField(payload, QStringLiteral("value")) : payload);
                 });
}

void DebuggerService::emitPrettyVars(QVector<DebugVar> vars, bool asWatches) {
  if (vars.isEmpty()) {
    if (asWatches) emit watchesChanged({});
    else emit localsChanged({});
    return;
  }
  const int gen = generation_;
  auto out = std::make_shared<QVector<DebugVar>>(std::move(vars));
  auto left = std::make_shared<int>(out->size());
  for (int i = 0; i < out->size(); ++i) {
    const QString expr = out->at(i).name;
    const QString raw = out->at(i).value;
    enrichValue(expr, raw, gen, [this, out, left, i, gen, asWatches](const QString& pretty) {
      if (gen != generation_) return;
      (*out)[i].value = pretty;
      if (--(*left) == 0) {
        if (asWatches) emit watchesChanged(*out);
        else emit localsChanged(*out);
      }
    });
  }
}

void DebuggerService::fetchIndexed(const QString& indexedFmt, int total, int gen,
                                   std::function<void(QString pretty)> done) {
  const int shown = qMin(total, 24);
  if (shown <= 0) {
    if (done) done(QStringLiteral("[]"));
    return;
  }
  auto elems = std::make_shared<QStringList>();
  elems->fill(QStringLiteral("?"), shown);
  auto left = std::make_shared<int>(shown);
  const QString derefFmt = QStringLiteral("*(&(%1))").arg(indexedFmt);
  for (int i = 0; i < shown; ++i) {
    const QString derefExpr = derefFmt.arg(i);
    const QString rawExpr = indexedFmt.arg(i);
    evalExpr(derefExpr, gen, [this, elems, left, i, total, shown, gen, done, rawExpr](
                                 bool ok, const QString& val) {
      if (gen != generation_) return;
      const auto finishOne = [elems, left, i, total, shown, done](const QString& pretty) {
        (*elems)[i] = pretty;
        if (--(*left) == 0 && done) done(formatAlgoSequence(*elems, total, shown));
      };
      if (ok && !isRefAddressValue(val)) {
        finishOne(compactDebugElem(val));
        return;
      }
      evalExpr(rawExpr, gen, [elems, left, i, total, shown, gen, this, done, finishOne](
                                 bool ok2, const QString& val2) {
        if (gen != generation_) return;
        finishOne(ok2 ? compactDebugElem(val2) : QStringLiteral("?"));
      });
    });
  }
}

void DebuggerService::fetchByIterator(const QString& wrapped, int totalHint, int gen,
                                      std::function<void(QString pretty)> done) {
  const auto at = [wrapped](int i) {
    if (i <= 0) return QStringLiteral("*(%1.begin())").arg(wrapped);
    return QStringLiteral("*(std::next(%1.begin(), %2))").arg(wrapped).arg(i);
  };
  evalExpr(at(0), gen, [this, wrapped, totalHint, gen, done, at](bool ok0, const QString& first) {
    if (gen != generation_) return;
    if (!ok0 || first.trimmed().isEmpty() || isOpaqueDebugValue(first)) {
      if (done) done({});
      return;
    }
    const bool asMap = looksLikePairValue(first);
    const int shown = totalHint > 0 ? qMin(totalHint, 24) : 24;
    if (shown <= 1) {
      if (done)
        done(asMap ? formatAssocMap({formatAssocPair(first)}, 1, 1)
                   : formatAlgoSequence({compactDebugElem(first)}, 1, 1));
      return;
    }
    auto elems = std::make_shared<QStringList>();
    elems->fill(QString(), shown);
    (*elems)[0] = asMap ? formatAssocPair(first) : compactDebugElem(first);
    auto left = std::make_shared<int>(shown - 1);
    auto valid = std::make_shared<int>(1);
    if (*left == 0) {
      if (done)
        done(asMap ? formatAssocMap(*elems, totalHint > 0 ? totalHint : 1, 1)
                   : formatAlgoSequence(*elems, totalHint > 0 ? totalHint : 1, 1));
      return;
    }
    for (int i = 1; i < shown; ++i) {
      evalExpr(at(i), gen, [this, elems, left, valid, i, shown, totalHint, asMap, gen, done](
                               bool ok, const QString& val) {
        if (gen != generation_) return;
        if (ok && !val.trimmed().isEmpty() && !isOpaqueDebugValue(val)) {
          (*elems)[i] = asMap ? formatAssocPair(val) : compactDebugElem(val);
          ++(*valid);
        }
        if (--(*left) == 0 && done) {
          QStringList used;
          for (const QString& e : *elems) {
            if (!e.isEmpty()) used << e;
          }
          const int total = totalHint > 0 ? totalHint : used.size();
          done(asMap ? formatAssocMap(used, total, used.size())
                     : formatAlgoSequence(used, total, used.size()));
        }
      });
    }
  });
}

void DebuggerService::walkListNode(const QString& expr, int gen,
                                   std::function<void(QString pretty)> done) {
  auto vals = std::make_shared<QStringList>();
  auto visit = std::make_shared<std::function<void(QString)>>();
  *visit = [this, gen, done, vals, visit](const QString& node) {
    if (gen != generation_) return;
    if (vals->size() >= 16) {
      if (done) done(formatListNodeChain(*vals, true, false));
      return;
    }
    evalExpr(node + QStringLiteral("->val"), gen,
             [this, gen, done, vals, visit, node](bool ok, const QString& val) {
               if (gen != generation_) return;
               if (!ok || isOpaqueDebugValue(val) || val.trimmed().isEmpty()) {
                 if (done) done({});
                 return;
               }
               vals->push_back(compactDebugElem(val));
               evalExpr(node + QStringLiteral("->next"), gen,
                        [this, gen, done, vals, visit, node](bool okNext, const QString& nxt) {
                          if (gen != generation_) return;
                          if (!okNext || isNullPtrValue(nxt)) {
                            if (done) done(formatListNodeChain(*vals, false, true));
                            return;
                          }
                          (*visit)(QStringLiteral("(%1->next)").arg(node));
                        });
             });
  };
  (*visit)(QStringLiteral("(%1)").arg(expr));
}

QString DebuggerService::stdcxxPrintersDir() const {
  if (!toolchain_ || toolchain_->info().binDir.isEmpty()) return {};
  const QDir share(QDir(toolchain_->info().binDir).filePath(QStringLiteral("../share")));
  const QStringList gccs = share.entryList({QStringLiteral("gcc-*")}, QDir::Dirs);
  for (const QString& gcc : gccs) {
    const QString py = QDir::cleanPath(share.filePath(gcc) + QStringLiteral("/python"));
    if (QFileInfo::exists(py + QStringLiteral("/libstdcxx/v6/printers.py")))
      return QDir::fromNativeSeparators(py);
  }
  return {};
}

void DebuggerService::fetchHashMap(const QString& wrapped, int gen,
                                   std::function<void(QString pretty)> done) {
  evalExpr(wrapped + QStringLiteral("._M_h._M_element_count"), gen,
           [this, wrapped, gen, done](bool okCount, const QString& countVal) {
             if (gen != generation_) return;
             bool nOk = false;
             const int n = parseMiInt(countVal, &nOk);
             evalExpr(wrapped + QStringLiteral("._M_h._M_before_begin._M_nxt"), gen,
                      [this, gen, done, okCount, nOk, n](bool okPtr, const QString& ptrVal) {
                        if (gen != generation_) return;
                        const QString addr = extractHexAddr(ptrVal);
                        const bool looksHash = okCount && nOk;
                        if (looksHash && n == 0) {
                          if (done) done(QStringLiteral("{}"));
                          return;
                        }
                        if (!okPtr || addr.isEmpty() || addr == QLatin1String("0x0") ||
                            isNullPtrValue(ptrVal)) {
                          if (done) done(looksHash ? QStringLiteral("{… %1 项}").arg(n) : QString());
                          return;
                        }
                        auto entries = std::make_shared<QStringList>();
                        auto offTried = std::make_shared<int>(-1);
                        auto visit = std::make_shared<std::function<void(QString)>>();
                        *visit = [this, gen, done, entries, visit, n, nOk, offTried](const QString& nodeAddr) {
                          if (gen != generation_) return;
                          if (nodeAddr.isEmpty() || nodeAddr == QLatin1String("0x0") ||
                              entries->size() >= 24) {
                            const int total = nOk && n > 0 ? n : entries->size();
                            if (done) {
                              if (entries->isEmpty())
                                done(total > 0 ? QStringLiteral("{… %1 项}").arg(total) : QStringLiteral("{}"));
                              else
                                done(formatAssocMap(*entries, total, entries->size()));
                            }
                            return;
                          }
                          const auto tryOff = std::make_shared<std::function<void(int)>>();
                          *tryOff = [this, gen, done, entries, visit, n, nOk, offTried, nodeAddr,
                                     tryOff](int off) {
                            if (gen != generation_) return;
                            const QString keyExpr =
                                QStringLiteral("*(int *)((char *)%1 + %2)").arg(nodeAddr).arg(off);
                            const QString valExpr =
                                QStringLiteral("*(int *)((char *)%1 + %2)").arg(nodeAddr).arg(off + 4);
                            evalExpr(keyExpr, gen, [this, gen, done, entries, visit, n, nOk, offTried,
                                                    nodeAddr, tryOff, off, valExpr](bool okK, const QString& kVal) {
                              if (gen != generation_) return;
                              bool kOk = false;
                              parseMiInt(kVal, &kOk);
                              if (!okK || !kOk) {
                                if (off == 8) {
                                  (*tryOff)(16);
                                  return;
                                }
                                const int total = nOk && n > 0 ? n : entries->size();
                                if (done)
                                  done(entries->isEmpty()
                                           ? (total > 0 ? QStringLiteral("{… %1 项}").arg(total)
                                                        : QStringLiteral("{}"))
                                           : formatAssocMap(*entries, total, entries->size()));
                                return;
                              }
                              *offTried = off;
                              evalExpr(valExpr, gen, [this, gen, entries, visit, nodeAddr, kVal](
                                                         bool okV, const QString& vVal) {
                                if (gen != generation_) return;
                                entries->push_back(compactDebugElem(kVal) + QStringLiteral(": ") +
                                                   (okV ? compactDebugElem(vVal) : QStringLiteral("?")));
                                evalExpr(QStringLiteral("*((void **)%1)").arg(nodeAddr), gen,
                                         [this, visit, gen](bool okN, const QString& nxt) {
                                           if (gen != generation_) return;
                                           (*visit)(okN ? extractHexAddr(nxt) : QString());
                                         });
                              });
                            });
                          };
                          (*tryOff)(*offTried >= 0 ? *offTried : 8);
                        };
                        (*visit)(addr);
                      });
           });
}

void DebuggerService::enrichValue(const QString& expr, const QString& raw, int gen,
                                  std::function<void(QString pretty)> done) {
  if (const QString mapped = formatStdPrinterMap(raw); !mapped.isEmpty()) {
    if (done) done(mapped);
    return;
  }
  if (isSimpleDebugValue(raw)) {
    if (done) done(raw);
    return;
  }
  const QString wrapped = QStringLiteral("(%1)").arg(expr);
  evalExpr(wrapped, gen, [this, expr, wrapped, raw, gen, done](bool okSelf, const QString& selfVal) {
    if (gen != generation_) return;
    if (okSelf) {
      if (const QString mapped = formatStdPrinterMap(selfVal); !mapped.isEmpty()) {
        if (done) done(mapped);
        return;
      }
    }
    evalExpr(wrapped + QStringLiteral(".c_str()"), gen, [this, expr, wrapped, raw, gen, done](
                                                            bool okStr, const QString& strVal) {
      if (gen != generation_) return;
      if (okStr && !isOpaqueDebugValue(strVal) &&
          (strVal.trimmed().startsWith(QLatin1Char('"')) || strVal.contains(QLatin1Char('\'')))) {
        if (done) done(strVal.trimmed());
        return;
      }
      evalExpr(wrapped + QStringLiteral(".size()"), gen, [this, expr, wrapped, raw, gen, done](
                                                             bool okSize, const QString& sizeVal) {
        if (gen != generation_) return;
        bool sizeOk = false;
        const int n = parseMiInt(sizeVal, &sizeOk);
        if (okSize && sizeOk && n >= 0 && n < 1000000) {
          if (n == 0) {
            if (done) done(QStringLiteral("{}"));
            return;
          }
          fetchByIterator(wrapped, n, gen, [this, wrapped, n, gen, done](const QString& itPretty) {
            if (gen != generation_) return;
            if (!itPretty.isEmpty()) {
              if (done) done(itPretty);
              return;
            }
            fetchHashMap(wrapped, gen, [this, wrapped, n, gen, done](const QString& hashPretty) {
              if (gen != generation_) return;
              if (!hashPretty.isEmpty()) {
                if (done) done(hashPretty);
                return;
              }
              const QString idx = wrapped + QStringLiteral("[%1]");
              evalExpr(idx.arg(0), gen, [this, n, gen, done, idx](bool ok0, const QString&) {
                if (gen != generation_) return;
                if (ok0) {
                  fetchIndexed(idx, n, gen, done);
                  return;
                }
                if (done) done(QStringLiteral("{… %1 项}").arg(n));
              });
            });
          });
          return;
        }
        fetchByIterator(wrapped, -1, gen, [this, expr, wrapped, raw, gen, done](const QString& itPretty) {
          if (gen != generation_) return;
          if (!itPretty.isEmpty()) {
            if (done) done(itPretty);
            return;
          }
          walkListNode(expr, gen, [this, wrapped, raw, gen, done](const QString& listPretty) {
            if (gen != generation_) return;
            if (!listPretty.isEmpty()) {
              if (done) done(listPretty);
              return;
            }
            fetchHashMap(wrapped, gen, [this, wrapped, raw, gen, done](const QString& hashPretty) {
              if (gen != generation_) return;
              if (!hashPretty.isEmpty()) {
                if (done) done(hashPretty);
                return;
              }
              evalExpr(wrapped + QStringLiteral(".first"), gen,
                       [this, wrapped, raw, gen, done](bool okF, const QString& first) {
                         if (gen != generation_) return;
                         if (!okF) {
                           if (done) done(raw);
                           return;
                         }
                         evalExpr(wrapped + QStringLiteral(".second"), gen,
                                  [raw, done, first](bool okS, const QString& second) {
                                    if (!okS) {
                                      if (done) done(raw);
                                      return;
                                    }
                                    if (done)
                                      done(QStringLiteral("{%1, %2}")
                                               .arg(compactDebugElem(first), compactDebugElem(second)));
                                  });
                       });
            });
          });
        });
      });
    });
  });
}

void DebuggerService::stop() {
  ++generation_;
  if (session_) {
    session_->stop();
    session_->deleteLater();
    session_ = nullptr;
  }
  if (state_ != DebugState::Idle) {
    setState(DebugState::Idle);
    emit sessionEnded();
  }
}

void DebuggerService::cont() {
  if (!guard() || state_ != DebugState::Stopped) return;
  setState(DebugState::Running);
  session_->send(QStringLiteral("-exec-continue"));
}

void DebuggerService::pause() {
  if (!guard() || state_ != DebugState::Running) return;
  session_->interrupt();
}

void DebuggerService::stepOver() {
  if (!guard() || state_ != DebugState::Stopped) return;
  setState(DebugState::Running);
  session_->send(QStringLiteral("-exec-next"));
}

void DebuggerService::stepInto() {
  if (!guard() || state_ != DebugState::Stopped) return;
  setState(DebugState::Running);
  session_->send(QStringLiteral("-exec-step"));
}

void DebuggerService::stepOut() {
  if (!guard() || state_ != DebugState::Stopped) return;
  setState(DebugState::Running);
  session_->send(QStringLiteral("-exec-finish"));
}

void DebuggerService::selectFrame(int level) {
  if (!guard() || state_ != DebugState::Stopped) return;
  session_->send(QStringLiteral("-stack-select-frame %1").arg(level),
                 [this](bool ok, const QString&) {
                   if (ok) refreshStoppedViews();
                 });
}

void DebuggerService::addWatch(const QString& expr) {
  const QString t = expr.trimmed();
  if (t.isEmpty()) return;
  watches_.push_back(t);
  if (state_ == DebugState::Stopped) evalWatches();
}

void DebuggerService::removeWatch(int index) {
  if (index < 0 || index >= watches_.size()) return;
  watches_.removeAt(index);
  if (state_ == DebugState::Stopped) evalWatches();
}

}  // namespace alg
