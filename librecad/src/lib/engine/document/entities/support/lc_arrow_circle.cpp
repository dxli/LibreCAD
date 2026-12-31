/*
 * ********************************************************************************
 * This file is part of the LibreCAD project, a 2D CAD program
 *
 * Copyright (C) 2025 LibreCAD.org
 * Copyright (C) 2025 sand1024
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 * ********************************************************************************
 */

#include "lc_arrow_circle.h"

#include <cmath>

#include "rs_painter.h"

LC_ArrowCircle::LC_ArrowCircle(RS_EntityContainer* container, const RS_Vector& point, const double dirAngle, const double size,
                               const CircleArrowSubtype subType) : LC_DimArrowPoly(container, point, dirAngle, size), m_subType{subType} {
    createVertexes(size);
}

RS_Entity* LC_ArrowCircle::clone() const {
    return new LC_ArrowCircle(*this);
}

void LC_ArrowCircle::draw(RS_Painter* painter) {
    const RS_Vector center = vertexAt(2);
    m_ellipse.draw(painter, center, m_subType == DOT);

    switch (m_subType) {
        case DOT: {
            painter->drawLineWCS(vertexAt(0), vertexAt(1));
            break;
        }
        case DOT_BLANK: {
            painter->drawLineWCS(vertexAt(0), vertexAt(1));
            break;
        }
        case ORIGIN_INDICATOR: {
            painter->drawLineWCS(vertexAt(0), vertexAt(2));
            break;
        }
        case ORIGIN_INDICATOR2: {
            painter->drawLineWCS(vertexAt(0), vertexAt(1));
            m_innerEllipse.draw(painter, center, false);
            break;
        }
    }
}

void LC_ArrowCircle::doCalculateBorders() {
    LC_DimArrowPoly::doCalculateBorders();
    const RS_Vector center = vertexAt(2);
    m_ellipse.includeBounds(center, m_minV, m_maxV);
    if (m_subType == ORIGIN_INDICATOR2) m_innerEllipse.includeBounds(center, m_minV, m_maxV);
}

void LC_ArrowCircle::doRotate(const RS_Vector& center, const RS_Vector& angleVector) {
    LC_DimArrowPoly::doRotate(center, angleVector);
    m_ellipse.rotate(angleVector);
    m_innerEllipse.rotate(angleVector);
}

void LC_ArrowCircle::doScale(const RS_Vector& center, const RS_Vector& factor) {
    LC_DimArrowPoly::doScale(center, factor);
    m_ellipse.scale(factor);
    m_innerEllipse.scale(factor);
}

void LC_ArrowCircle::doMirror(const RS_Vector& axisPoint1, const RS_Vector& axisPoint2) {
    LC_DimArrowPoly::doMirror(axisPoint1, axisPoint2);
    m_ellipse.mirror(axisPoint1, axisPoint2);
    m_innerEllipse.mirror(axisPoint1, axisPoint2);
}

void LC_ArrowCircle::createVertexes(const double size) {
    initVertexes(6);

    double halfSize = size / 2.0;

    setVertex(0, {-size, 0}); // dimline end
    setVertex(1, {-halfSize, 0}); // connection line
    setVertex(2, {0, 0}); // center
    // just boundary points used for nearest point only
    setVertex(3, {0, halfSize});
    setVertex(4, {0, -halfSize});
    setVertex(5, {halfSize, 0});

    m_ellipse.setCircle(std::abs(size) * 0.5);
    m_innerEllipse.setCircle(std::abs(size) * 0.25);

    positionFromZero();
    calculateBorders();
}
