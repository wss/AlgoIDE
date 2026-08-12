#include <gtest/gtest.h>

#include "infra/secure_storage.h"

TEST(SecureStorageTest, EncryptDecryptRoundTrip) {
  alg::SecureStorage storage;
  const QByteArray plain = "LEETCODE_SESSION=abc123; csrftoken=xyz; _ga=GA1.2.1";
  const QByteArray cipher = storage.encrypt(plain);
  ASSERT_FALSE(cipher.isEmpty());
  EXPECT_NE(cipher, plain);
  EXPECT_EQ(storage.decrypt(cipher), plain);
}

#ifdef Q_OS_WIN
TEST(SecureStorageTest, DecryptGarbageFailsOnWindows) {
  alg::SecureStorage storage;
  EXPECT_TRUE(storage.decrypt("not-a-dpapi-blob").isEmpty());
}
#endif

TEST(SecureStorageTest, EmptyInputIsEmptyOutput) {
  alg::SecureStorage storage;
  EXPECT_TRUE(storage.encrypt(QByteArray()).isEmpty());
  EXPECT_TRUE(storage.decrypt(QByteArray()).isEmpty());
}
