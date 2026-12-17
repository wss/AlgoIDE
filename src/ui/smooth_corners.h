#pragma once

#include <QColor>
#include <QPainterPath>
#include <QRectF>

class QPainter;

namespace alg::ui {

// Figma 风格 squircle 近似：曲率从零渐入圆弧，再渐出到直边。
// 直角路径参数来源于 Figma 的 Desperately Seeking Squircles 及
// phamfoo/figma-squircle（MIT，Copyright (c) 2021 Tien Pham）。
// 许可全文见 licenses/figma-squircle/LICENSE.txt；此处独立移植为 QPainterPath。
QPainterPath smoothRectanglePath(const QRectF& rect, qreal radius, qreal smoothing = 0.6);

void paintSmoothSurface(QPainter* painter, const QRectF& rect, qreal radius,
                        const QColor& fill, const QColor& stroke, qreal borderWidth = 1.0);

}  // namespace alg::ui
