function Controller() {}

function setPageTitle(page, title, subtitle)
{
    if (page == null)
        return;
    page.title = title;
    if (subtitle && page.SubTitleLabel)
        page.SubTitleLabel.setText(subtitle);
}

Controller.prototype.IntroductionPageCallback = function()
{
    var page = gui.currentPageWidget();
    setPageTitle(page, "欢迎", "面向算法题练习的本地桌面环境");
    if (page != null && page.MessageLabel) {
        page.MessageLabel.setText(
            "完成登录、选题、编码、本地测试与提交判题的完整刷题流程。\n\n" +
            "• 登录 LeetCode，浏览与搜索题库\n" +
            "• C++17 编辑器编写与调试\n" +
            "• 本地运行 / 测试，一键提交判题\n\n" +
            "点击「下一步」继续。"
        );
    }
}

Controller.prototype.TargetDirectoryPageCallback = function()
{
    setPageTitle(gui.currentPageWidget(), "选择安装位置", "请选择 AlgoIDE 的安装目录");
}

Controller.prototype.ComponentSelectionPageCallback = function()
{
    setPageTitle(gui.currentPageWidget(), "选择安装内容", "可按需勾选 MinGW 工具链组件");
}

Controller.prototype.LicenseAgreementPageCallback = function()
{
    setPageTitle(gui.currentPageWidget(), "许可协议", "请阅读并同意 GPL-3.0 许可条款");
}

Controller.prototype.StartMenuDirectoryPageCallback = function()
{
    setPageTitle(gui.currentPageWidget(), "开始菜单文件夹", "安装完成后可从开始菜单启动 AlgoIDE");
}

Controller.prototype.ReadyForInstallationPageCallback = function()
{
    setPageTitle(gui.currentPageWidget(), "准备开始安装", "确认安装位置与组件后开始复制文件");
}

Controller.prototype.PerformInstallationPageCallback = function()
{
    setPageTitle(gui.currentPageWidget(), "正在安装", "请稍候，正在部署主程序与运行库…");
}

Controller.prototype.FinishedPageCallback = function()
{
    setPageTitle(gui.currentPageWidget(), "安装完成", "AlgoIDE 已安装，可以开始刷题了");
    var page = gui.currentPageWidget();
    if (page != null && page.MessageLabel) {
        page.MessageLabel.setText(
            "感谢安装 AlgoIDE Preview。\n\n" +
            "首次启动请先登录 LeetCode 账号，然后选择题目开始练习。"
        );
    }
}
