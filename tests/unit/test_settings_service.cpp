#include <gtest/gtest.h>

#include <QDir>
#include <QTemporaryDir>

#include "core/settings_service.h"
#include "infra/sqlite_store.h"

namespace alg {
namespace {

class SettingsServiceTest : public ::testing::Test {
 protected:
  void SetUp() override {
    tempDir_ = std::make_unique<QTemporaryDir>();
    ASSERT_TRUE(tempDir_->isValid());
    store_ = std::make_unique<SqliteStore>();
    const QString dbPath = QDir(tempDir_->path()).filePath(QStringLiteral("test.db"));
    ASSERT_TRUE(store_->open(dbPath));
    settings_ = std::make_unique<SettingsService>(store_.get());
  }

  std::unique_ptr<QTemporaryDir> tempDir_;
  std::unique_ptr<SqliteStore> store_;
  std::unique_ptr<SettingsService> settings_;
};

TEST_F(SettingsServiceTest, Defaults) {
  EXPECT_EQ(settings_->autosaveIntervalSec(), 60);
  EXPECT_EQ(settings_->runTimeoutMs(), 15000);
  EXPECT_EQ(settings_->compileTimeoutMs(), 30000);
  EXPECT_EQ(settings_->judgeFastPollMs(), 2000);
  EXPECT_EQ(settings_->judgePollIntervalMs(), 60000);
  EXPECT_EQ(settings_->judgeMaxRetries(), 5);
  EXPECT_EQ(settings_->listFreshnessHours(), 24);
  EXPECT_EQ(settings_->themeMode(), QStringLiteral("dark"));
  EXPECT_TRUE(settings_->uiLayoutState().isEmpty());
  EXPECT_EQ(settings_->ideFontPointSize(), 10);
  EXPECT_EQ(settings_->editorFontPointSize(), 12);
  EXPECT_TRUE(settings_->editorFgColor().isEmpty());
}

TEST_F(SettingsServiceTest, RoundTripAndPersist) {
  settings_->setAutosaveIntervalSec(120);
  settings_->setRunTimeoutMs(8000);
  settings_->setCompileTimeoutMs(45000);
  settings_->setJudgePoll(3000, 45000, 7);
  settings_->setListFreshnessHours(48);
  settings_->setThemeMode(QStringLiteral("light"));
  settings_->setUiLayoutState(QStringLiteral("eyJ2ZXJzaW9uIjoxfQ=="));
  settings_->setIdeFontPointSize(12);
  settings_->setEditorFontPointSize(16);
  settings_->setEditorFgColor(QStringLiteral("#AABBCC"));

  // 同进程重读
  EXPECT_EQ(settings_->autosaveIntervalSec(), 120);
  EXPECT_EQ(settings_->runTimeoutMs(), 8000);
  EXPECT_EQ(settings_->compileTimeoutMs(), 45000);
  EXPECT_EQ(settings_->judgeFastPollMs(), 3000);
  EXPECT_EQ(settings_->judgePollIntervalMs(), 45000);
  EXPECT_EQ(settings_->judgeMaxRetries(), 7);
  EXPECT_EQ(settings_->listFreshnessHours(), 48);
  EXPECT_EQ(settings_->themeMode(), QStringLiteral("light"));
  EXPECT_EQ(settings_->uiLayoutState(), QStringLiteral("eyJ2ZXJzaW9uIjoxfQ=="));
  EXPECT_EQ(settings_->ideFontPointSize(), 12);
  EXPECT_EQ(settings_->editorFontPointSize(), 16);
  EXPECT_EQ(settings_->editorFgColor(), QStringLiteral("#aabbcc"));

  // 新实例（模拟重启）仍可读到
  SettingsService reloaded(store_.get());
  EXPECT_EQ(reloaded.autosaveIntervalSec(), 120);
  EXPECT_EQ(reloaded.themeMode(), QStringLiteral("light"));
  EXPECT_EQ(reloaded.uiLayoutState(), QStringLiteral("eyJ2ZXJzaW9uIjoxfQ=="));

  settings_->setUiLayoutState(QString());
  EXPECT_TRUE(settings_->uiLayoutState().isEmpty());
}

TEST_F(SettingsServiceTest, OverwriteExistingValue) {
  settings_->setAutosaveIntervalSec(30);
  settings_->setAutosaveIntervalSec(90);
  EXPECT_EQ(settings_->autosaveIntervalSec(), 90);
}

TEST_F(SettingsServiceTest, ClampsFontSettings) {
  settings_->setIdeFontPointSize(3);
  EXPECT_EQ(settings_->ideFontPointSize(), 8);
  settings_->setIdeFontPointSize(99);
  EXPECT_EQ(settings_->ideFontPointSize(), 16);
  settings_->setEditorFontPointSize(1);
  EXPECT_EQ(settings_->editorFontPointSize(), 10);
  settings_->setEditorFontPointSize(48);
  EXPECT_EQ(settings_->editorFontPointSize(), 24);
  settings_->setEditorFgColor(QStringLiteral("not-a-color"));
  EXPECT_TRUE(settings_->editorFgColor().isEmpty());
}

}  // namespace
}  // namespace alg
