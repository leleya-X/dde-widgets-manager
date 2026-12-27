// SPDX-FileCopyrightText: 2026 Deepin Plugin Research Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include <dfm-extension/dfm-extension.h>
#include <dfm-extension/menu/dfmextaction.h>
#include <dfm-extension/menu/dfmextmenu.h>
#include <dfm-extension/menu/dfmextmenuproxy.h>

#include <QProcess>
#include <QDebug>
#include <QStringList>

namespace {

class PluginManagerMenuPlugin : public DFMEXT::DFMExtMenuPlugin
{
public:
    PluginManagerMenuPlugin()
    {
        registerInitialize([this](DFMEXT::DFMExtMenuProxy *proxy) {
            m_proxy = proxy;
        });
        registerBuildEmptyAreaMenu([this](DFMEXT::DFMExtMenu *main,
                                          const std::string &currentPath,
                                          bool onDesktop) {
            return buildDesktopEmptyAreaMenu(main, currentPath, onDesktop);
        });
    }

private:
    bool buildDesktopEmptyAreaMenu(DFMEXT::DFMExtMenu *main,
                                   const std::string &currentPath,
                                   bool onDesktop)
    {
        Q_UNUSED(currentPath);
        if (!m_proxy || !main || !onDesktop)
            return false;

        DFMEXT::DFMExtAction *action = m_proxy->createAction();
        if (!action)
            return false;

        action->setText("编辑小组件");
        action->setIcon("preferences-system");
        action->registerTriggered([](DFMEXT::DFMExtAction *, bool) {
            // 交给管理器处理单实例：已有实例会通过 D-Bus 进入编辑模式，
            // 没有实例时以 --hidden --edit 启动并直接进入编辑模式。
            qInfo() << "dde-plugin-manager: desktop menu edit action triggered";
            QProcess::startDetached(QStringLiteral("/usr/bin/dde-plugin-manager"),
                                    {QStringLiteral("--hidden"), QStringLiteral("--edit")});
        });
        main->addAction(action);
        return true;
    }

    DFMEXT::DFMExtMenuProxy *m_proxy = nullptr;
};

PluginManagerMenuPlugin *g_menuPlugin = nullptr;

} // namespace

extern "C" void dfm_extension_initialize()
{
    if (!g_menuPlugin) {
        g_menuPlugin = new PluginManagerMenuPlugin();
        qInfo() << "dde-plugin-manager: desktop menu extension initialized";
    }
}

extern "C" void dfm_extension_shutdown()
{
    delete g_menuPlugin;
    g_menuPlugin = nullptr;
}

extern "C" void dfm_extension_initiliaze()
{
    dfm_extension_initialize();
}

extern "C" DFMEXT::DFMExtMenuPlugin *dfm_extension_menu()
{
    return g_menuPlugin;
}

extern "C" DFMEXT::DFMExtEmblemIconPlugin *dfm_extension_emblem()
{
    return nullptr;
}

extern "C" DFMEXT::DFMExtWindowPlugin *dfm_extension_window()
{
    return nullptr;
}

extern "C" DFMEXT::DFMExtFilePlugin *dfm_extension_file()
{
    return nullptr;
}
