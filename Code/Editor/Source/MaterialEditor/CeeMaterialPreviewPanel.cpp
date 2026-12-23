/*
 * Copyright (c) Cross-Engine Editor Project.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#include <MaterialEditor/CeeMaterialPreviewPanel.h>

#include <QImage>
#include <QComboBox>
#include <QHBoxLayout>
#include <QPainter>
#include <QToolButton>
#include <QVBoxLayout>

namespace CrossEngineEditor
{
    CeeMaterialPreviewPanel::CeeMaterialPreviewPanel(QWidget* parent)
        : QWidget(parent)
    {
        setMinimumSize(128, 128);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setFocusPolicy(Qt::ClickFocus);
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        m_controls = new QWidget(this);
        m_controls->setFixedHeight(39);
        auto* tools = new QHBoxLayout(m_controls);
        tools->setContentsMargins(4, 0, 4, 0);
        tools->setSpacing(4);
        m_checker = new QToolButton(m_controls);
        m_checker->setObjectName("MaterialTransparencyGrid");
        m_checker->setIcon(QIcon(":/stylesheet/img/UI20/toolbar/Grid.svg"));
        m_checker->setCheckable(true);
        m_checker->setAutoRaise(true);
        m_checker->setToolTip(tr("Show the transparency grid"));
        m_checker->setAccessibleName(m_checker->toolTip());
        tools->addWidget(m_checker);
        m_zoom = new QComboBox(m_controls);
        m_zoom->setObjectName("MaterialPreviewZoom");
        m_zoom->setAccessibleName(tr("Preview zoom"));
        m_zoom->setToolTip(tr("At 100%, one image pixel occupies one display pixel"));
        m_zoom->addItem(tr("Fit"), 0);
        for (int percent : { 25, 50, 100, 200 })
        {
            m_zoom->addItem(tr("%1%").arg(percent), percent);
        }
        tools->addWidget(m_zoom);
        tools->addStretch();
        layout->addWidget(m_controls);
        layout->addStretch();
        m_controls->setEnabled(false);
        connect(m_zoom, &QComboBox::currentIndexChanged, this, [this] { update(); });
        connect(m_checker, &QToolButton::toggled, this, [this] { update(); });
    }

    void CeeMaterialPreviewPanel::SetImageData(uint32_t w, uint32_t h, const AZStd::vector<AZ::u8>& pixels)
    {
        if (w == 0 || h == 0 || w > INT_MAX / 4 || h > INT_MAX || pixels.size() / 4 / h < w)
        {
            return;
        }

        m_image = QImage(pixels.data(), int(w), int(h), int(w * 4), QImage::Format_RGBA8888).copy();
        m_controls->setEnabled(!m_image.isNull());
        m_dirty = false;
        update();
    }

    void CeeMaterialPreviewPanel::ClearImage()
    {
        m_image = {};
        m_controls->setEnabled(false);
        m_dirty = false;
        update();
    }

    void CeeMaterialPreviewPanel::paintEvent([[maybe_unused]] QPaintEvent* event)
    {
        QPainter painter(this);
        painter.fillRect(rect(), palette().window());
        const QRect area = rect().adjusted(0, m_controls->height(), 0, 0);
        painter.setClipRect(area);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);

        if (!m_image.isNull())
        {
            const int percent = m_zoom->currentData().toInt();
            const QSizeF size = percent ? QSizeF(m_image.size()) * (percent / (100.0 * devicePixelRatioF())) :
                QSizeF(m_image.size()).scaled(area.size(), Qt::KeepAspectRatio);
            QRectF target(QPointF(), size);
            target.moveCenter(QRectF(area).center());
            if (m_checker->isChecked())
            {
                QPixmap tile(16, 16);
                tile.fill(QColor(80, 80, 80));
                QPainter grid(&tile);
                grid.fillRect(0, 0, 8, 8, QColor(110, 110, 110));
                grid.fillRect(8, 8, 8, 8, QColor(110, 110, 110));
                grid.end();
                painter.fillRect(target, QBrush(tile));
            }
            painter.drawImage(target, m_image);
        }
        else
        {
            painter.setPen(Qt::gray);
            painter.drawText(area, Qt::AlignCenter, tr("No Preview"));
        }
    }
} // namespace CrossEngineEditor
