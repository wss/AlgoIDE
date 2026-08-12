#pragma once

// 错误码约定：0xE0 前缀为应用错误，低位为模块/类型编号（TDD 6.12.1）。
// 0xE001 ~ 0xE006 由 M1 预留，M2+ 继续顺延。
namespace alg::err {

enum class Code : int {
  Ok = 0,

  // --- 通用 ---
  BadArgument = 0xE001,  // 参数非法
  Unsupported = 0xE002,  // 暂不支持（Manual Mode 等）
  IoFailure = 0xE003,    // 文件/磁盘 IO
  Internal = 0xE004,     // 未预期内部错误

  // --- 网络 / 会话 ---
  Network = 0xE005,         // 网络不可达 / 超时
  SessionExpired = 0xE006,  // 会话失效（401 等）
};

}  // namespace alg::err
