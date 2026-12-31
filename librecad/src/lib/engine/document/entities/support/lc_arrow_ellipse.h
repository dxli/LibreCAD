/* Copyright (C) 2026 LibreCAD.org. SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef LC_ARROW_ELLIPSE_H
#define LC_ARROW_ELLIPSE_H

#include <cmath>

#include "rs_painter.h"
#include "rs_vector.h"

// World-space conjugate axes of a circular arrowhead. Uniform transforms keep a
// circle; a nonuniform scale turns the same axes into an ellipse.
struct LC_ArrowEllipse {
    RS_Vector axisX{1., 0.};
    RS_Vector axisY{0., 1.};

    void setCircle(const double radius) {
        axisX = {radius, 0.};
        axisY = {0., radius};
    }

    void rotate(const RS_Vector& angleVector) {
        axisX.rotate(angleVector);
        axisY.rotate(angleVector);
    }

    void scale(const RS_Vector& factor) {
        axisX.scale(factor);
        axisY.scale(factor);
    }

    void mirror(const RS_Vector& axisPoint1, const RS_Vector& axisPoint2) {
        RS_Vector origin{0., 0.};
        axisX.mirror(origin, axisPoint2 - axisPoint1);
        axisY.mirror(origin, axisPoint2 - axisPoint1);
    }

    double extentX() const {
        return std::hypot(axisX.x, axisY.x);
    }

    double extentY() const {
        return std::hypot(axisX.y, axisY.y);
    }

    bool isCircle() const {
        const double rx = axisX.magnitude();
        const double ry = axisY.magnitude();
        return std::abs(rx - ry) <= 1e-12 * std::max(1., std::max(rx, ry))
            && std::abs(RS_Vector::dotP(axisX, axisY)) <= 1e-12 * std::max(1., rx * ry);
    }

    void includeBounds(const RS_Vector& center, RS_Vector& minV, RS_Vector& maxV) const {
        minV = RS_Vector::minimum(minV, {center.x - extentX(), center.y - extentY(), center.z});
        maxV = RS_Vector::maximum(maxV, {center.x + extentX(), center.y + extentY(), center.z});
    }

    void draw(RS_Painter* painter, const RS_Vector& center, const bool filled) const {
        if (painter == nullptr) return;
        if (isCircle()) {
            const double radius = axisX.magnitude();
            painter->drawCircleWCS(center, radius);
            if (filled) painter->drawFilledCircleWCS(center, radius);
            return;
        }
        const double xx = axisX.x * axisX.x + axisY.x * axisY.x;
        const double yy = axisX.y * axisX.y + axisY.y * axisY.y;
        const double xy = axisX.x * axisX.y + axisY.x * axisY.y;
        const double disc = std::hypot((xx - yy) * 0.5, xy);
        const double major = std::sqrt(std::max(0., (xx + yy) * 0.5 + disc));
        const double minor = std::sqrt(std::max(0., (xx + yy) * 0.5 - disc));
        if (!(major > 0.) || !(minor > 0.)) return;
        const double angle = 0.5 * std::atan2(2. * xy, xx - yy);
        painter->drawEllipseWCS(center, major, minor / major, angle * 180. / M_PI);
        if (!filled) return;
        constexpr int samples = 32;
        RS_Vector previous = center + axisX;
        for (int i = 1; i <= samples; ++i) {
            const double t = 2. * M_PI * i / samples;
            const RS_Vector next = center + axisX * std::cos(t) + axisY * std::sin(t);
            painter->drawFilledPolygonWCS(center, previous, next, next, RS_Vector(false));
            previous = next;
        }
    }
};

#endif
