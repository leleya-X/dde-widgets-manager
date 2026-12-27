# 设计规范落地：HIG + deepin 行云

本仓库的界面令牌集中在 `org.example.pluginmanager/Theme.js`，原则如下：

## 1. 栅格与间距（8px 栅格）

| 令牌 | 值 | 用途 |
|---|---|---|
| `spacingXs` | 4 | 标签内间距、图标与文字 |
| `spacingSm` | 8 | 行内元素、列表项间距 |
| `spacingMd` | 16 | 区块间距、列表左右边距 |
| `spacingLg` | 24 | 窗口内容边距 |
| `spacingXl` | 32 | 页面级留白 |

## 2. 圆角

| 令牌 | 值 | 用途 |
|---|---|---|
| `radiusPanel` | 18 | 顶层浮窗（D.DWindow.windowRadius） |
| `radiusCard` | 12 | 列表卡片 |
| `radiusControl` | 8 | 按钮/输入框 |

## 3. 字阶（DTK fontManager）

- 窗口标题：`t5`
- 卡片主标题（插件 ID）：`t7`
- 辅助信息（父级、版本、来源）：`t9`
- 注释/说明文字：`t10`
- 不自行写死字号，统一走 `D.DTK.fontManager.tN`

## 4. 色彩

- 文本/高亮/窗口色一律取自 `D.DTK.palette`（`windowText`、`highlight` 等）
- 卡片底色与描边用透明度叠加（`Theme.surfaceColor(dark)` / `Theme.borderColor(dark)`），
  不写死浅色/深色值，保证系统主题切换自动适配
- 错误提示使用语义色 `#d94c4c`

## 5. 交互

- 列表行高 68px，开关点击区域充足（≥ 36px 高）
- 窗口为 `LayerOverlay` 层，键盘交互 `OnDemand`，搜索框可点击聚焦
- 根面板（desktop/dock）不提供开关，显示“受保护”，防止误操作导致桌面不可用

## 6. 动效

- 令牌 `durationFast=120ms`、`durationNormal=200ms`（后续如加过渡动画统一引用）
- 当前版本保持克制，无额外装饰性动画

## 7. 可访问性

- 所有标签使用 `D.Label`，文本过长时 `elide` 省略，不截断布局
- 对比度依赖 DTK palette 的主题保证