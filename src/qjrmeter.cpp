/***************************************************************************
 Copyright (C) 2011 - Olivier ROUITS <olivier.rouits@free.fr>
 From Giuseppe Cigala code (qvumeter)

 This program is free software; you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation; either version 2 of the License, or
 (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program; if not, write to the
 Free Software Foundation, Inc.,
 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
 ***************************************************************************/
/**
* @file qjrmeter.cpp
* $Author$
* $Date$
* $Revision$
* @brief Implementation of QJRMeter class
*/

#include "qjrmeter.h"

#define QJRM_LEDHEIGHT 1
#define QJRM_LEDWIDTH 10
#define QJRM_BORDER 5

#define QJRM_LEDCOUNT (QJRM_MAXLEVEL - QJRM_MINLEVEL)
#define QJRM_LEDBARHEIGHT (QJRM_LEDCOUNT*(QJRM_LEDHEIGHT+1))
#define QJRM_WIDTH (2*QJRM_BORDER + QJRM_LEDWIDTH)
#define QJRM_HEIGHT (2*QJRM_BORDER + QJRM_LEDBARHEIGHT)

static double levelRatio(double level)
{
    return qBound(0.0, (level - QJRM_MINLEVEL) / (QJRM_MAXLEVEL - QJRM_MINLEVEL), 1.0);
}

QJRMeter::QJRMeter(QWidget *parent) : QWidget(parent)
{
    colorBack = QColor(60, 60, 60);
    colorLevel = Qt::white;
    colorHigh = Qt::red;
    colorLow = Qt::green;
    compLevel = -20;
    leftLevel = QJRM_MINLEVEL;
    rightLevel = QJRM_MINLEVEL;
    horizontal = false;
}


void QJRMeter::paintEvent(QPaintEvent *)
{
    paintBorder();
    paintBar();
}

void QJRMeter::paintBorder()
{
    QPainter painter(this);
    QColor light = Qt::white;
    QColor dark = colorBack.darker(140);
    const int w = width();
    const int h = height();

    painter.setPen(QPen(colorBack, 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));

    // left round side
    QLinearGradient gradL(0, 0, QJRM_BORDER, 0);
    gradL.setColorAt(0, light);
    gradL.setColorAt(1, colorBack);
    gradL.setSpread(QGradient::PadSpread);
    painter.setBrush(gradL);
    QRect borderL(0, 0, w/2, h);
    painter.drawRect(borderL);

    // right round side
    QLinearGradient gradR(w-QJRM_BORDER, 0, w, 0);
    gradR.setColorAt(0, colorBack);
    gradR.setColorAt(1, dark);
    gradR.setSpread(QGradient::PadSpread);
    painter.setBrush(gradR);
    QRect borderR(w/2, 0, w - w/2, h);
    painter.drawRect(borderR);
}

void QJRMeter::paintBar()
{
    QPainter painter(this);
    const QColor hiddenColor(40, 40, 40);
    const int border = QJRM_BORDER;
    const int trackX = border;
    const int trackY = border;
    const int trackW = qMax(0, width() - 2*border);
    const int trackH = qMax(0, height() - 2*border);

    if (trackW == 0 || trackH == 0)
        return;

    if (horizontal) {
        // Left to right progression, channel 1 on top, channel 2 below.
        QLinearGradient grad(trackX, trackY, trackX + trackW, trackY);
        grad.setColorAt(0, colorLow);
        grad.setColorAt(1, colorHigh);
        grad.setSpread(QGradient::PadSpread);

        const int channel1H = trackH / 2;
        const int channel2H = trackH - channel1H;
        const QRect channel1(trackX, trackY, trackW, channel1H);
        const QRect channel2(trackX, trackY + channel1H, trackW, channel2H);

        painter.setPen(Qt::NoPen);
        painter.fillRect(channel1, grad);
        painter.fillRect(channel2, grad);

        // Hide the part above each channel's current level.
        const int leftVisibleW = qRound(levelRatio(leftLevel) * trackW);
        const int rightVisibleW = qRound(levelRatio(rightLevel) * trackW);
        painter.fillRect(QRect(trackX + leftVisibleW, channel1.top(),
                               trackW - leftVisibleW, channel1H), hiddenColor);
        painter.fillRect(QRect(trackX + rightVisibleW, channel2.top(),
                               trackW - rightVisibleW, channel2H), hiddenColor);

        // Draw LED intersections.
        painter.setPen(QPen(Qt::black, 1));
        for (int i = 1; i < QJRM_LEDCOUNT; i++) {
            const int x = trackX + qRound(double(i) * trackW / QJRM_LEDCOUNT);
            painter.drawLine(x, trackY, x, trackY + trackH);
        }

        // Draw pause intersection.
        const int compX = trackX + qRound(levelRatio(compLevel) * trackW);
        painter.setPen(QPen(Qt::white, 1));
        painter.drawLine(compX, trackY, compX, trackY + trackH);
    }
    else {
        // Bottom to top progression, channel 1 on left, channel 2 on right.
        QLinearGradient grad(trackX, trackY + trackH, trackX, trackY);
        grad.setColorAt(0, colorLow);
        grad.setColorAt(1, colorHigh);
        grad.setSpread(QGradient::PadSpread);

        const int channel1W = trackW / 2;
        const int channel2W = trackW - channel1W;
        const QRect channel1(trackX, trackY, channel1W, trackH);
        const QRect channel2(trackX + channel1W, trackY, channel2W, trackH);

        painter.setPen(Qt::NoPen);
        painter.fillRect(channel1, grad);
        painter.fillRect(channel2, grad);

        // Hide the part above each channel's current level.
        const int leftVisibleH = qRound(levelRatio(leftLevel) * trackH);
        const int rightVisibleH = qRound(levelRatio(rightLevel) * trackH);
        painter.fillRect(QRect(channel1.left(), trackY,
                               channel1W, trackH - leftVisibleH), hiddenColor);
        painter.fillRect(QRect(channel2.left(), trackY,
                               channel2W, trackH - rightVisibleH), hiddenColor);

        // Draw LED intersections.
        painter.setPen(QPen(Qt::black, 1));
        for (int i = 1; i < QJRM_LEDCOUNT; i++) {
            const int y = trackY + qRound(double(i) * trackH / QJRM_LEDCOUNT);
            painter.drawLine(trackX, y, trackX + trackW, y);
        }

        // Draw pause intersection.
        const int compY = trackY + qRound((1.0 - levelRatio(compLevel)) * trackH);
        painter.setPen(QPen(Qt::white, 1));
        painter.drawLine(trackX, compY, trackX + trackW, compY);
    }
}


void QJRMeter::setColorBack(QColor color)
{
    colorBack = color;
    update();
}

void QJRMeter::setColorLevel(QColor color)
{
    colorLevel = color;
    update();
}

void QJRMeter::setColorHigh(QColor color)
{
    colorHigh = color;
    update();
}


void QJRMeter::setColorLow(QColor color)
{
    colorLow = color;
    update();
}

void QJRMeter::setHorizontal(bool horiz)
{
    horizontal = horiz;
    update();
}

void QJRMeter::setLeftLevel(double level)
{
    if (level > QJRM_MAXLEVEL)
    {
        leftLevel = QJRM_MAXLEVEL;
        update();
    }
    else if (level < QJRM_MINLEVEL)
    {
        leftLevel = QJRM_MINLEVEL;
        update();
    }
    else
    {
        leftLevel = level;
        update();
    }
}

void QJRMeter::setRightLevel(double level)
{
    if (level > QJRM_MAXLEVEL)
    {
        rightLevel = QJRM_MAXLEVEL;
        update();
    }
    else if (level < QJRM_MINLEVEL)
    {
        rightLevel = QJRM_MINLEVEL;
        update();
    }
    else
    {
        rightLevel = level;
        update();
    }
}


void QJRMeter::setCompLevel(double level)
{
    if (level > QJRM_MAXLEVEL)
    {
        compLevel = QJRM_MAXLEVEL;
        update();
    }
    else if (level < QJRM_MINLEVEL)
    {
        compLevel = QJRM_MINLEVEL;
        update();
    }
    else
    {
        compLevel = level;
        update();
    }
}

QSize QJRMeter::minimumSizeHint() const
{
    if (horizontal)
        return QSize(2*QJRM_BORDER + QJRM_LEDCOUNT, 2*QJRM_BORDER + 2);
    return QSize(2*QJRM_BORDER + 2, 2*QJRM_BORDER + QJRM_LEDCOUNT);
}

QSize QJRMeter::sizeHint() const
{
    if (horizontal)
        return QSize(QJRM_BORDER*2 + QJRM_LEDBARHEIGHT, QJRM_BORDER*2 + QJRM_LEDWIDTH);
    return QSize(QJRM_WIDTH, QJRM_HEIGHT);
}


