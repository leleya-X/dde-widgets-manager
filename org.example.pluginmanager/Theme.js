.pragma library

// 设计令牌：HIG + deepin 行云规范落地约定
// 原则：8px 栅格、克制圆角、语义色取自 DTK 调色板、统一动效时长

// 间距（8px 栅格）
var spacingXs = 4
var spacingSm = 8
var spacingMd = 16
var spacingLg = 24
var spacingXl = 32

// 圆角
var radiusPanel = 18
var radiusCard = 12
var radiusControl = 8

// 尺寸
var rowHeight = 68
var controlHeight = 36
var windowWidth = 780
var windowHeight = 600

// 动效（毫秒）
var durationFast = 120
var durationNormal = 200

// 字体（DTK 字阶：t0 最大，t10 最小）
// 标题 t5，卡片主标题 t7，辅助信息 t9

// 语义色辅助：基于 DTK palette，仅使用透明度叠加，不写死主题色
function surfaceColor(dark) {
    return dark ? Qt.rgba(1, 1, 1, 0.06) : Qt.rgba(0, 0, 0, 0.04)
}

function borderColor(dark) {
    return dark ? Qt.rgba(1, 1, 1, 0.10) : Qt.rgba(0, 0, 0, 0.08)
}
