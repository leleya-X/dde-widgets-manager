.pragma library

// 数值对齐 dde-clipboard:
//   dde-clipboard/constants.h
//   dde-clipboard/mainwindow.cpp  (initUI / geometryChanged)
//   dde-clipboard/itemwidget.cpp  (initUI / paintEvent)

// 窗口
var windowWidth = 300
var windowMargin = 10
var titleHeight = 56

// 卡片
var itemWidth = 280          // WindowWidth - 2 * WindowMargin
var itemHeight = 200         // ItemHeight（非文本条目高度）
var itemMargin = 10          // 卡片左右边距 + 卡片下方间距
var itemTitleHeight = 36
var itemStatusBarHeight = 30
var contentMargin = 21       // 内容区左右边距
var textContentTopMargin = 20
var textLineSpacing = 8
var closeButtonSize = 24     // ItemTitleHeight * 2 / 3
var itemRadius = 8

// 提示条 TipsWidget
var tipWidth = 280
var tipHeight = 30
var tipRadius = 6

// 透明度（0-255，来自 itemwidget.cpp / tipswidget.cpp）
var hoverAlpha = 200
var unHoverAlpha = 80
var titleAlpha = 80
var tipAlpha = 60
