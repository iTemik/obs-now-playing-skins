// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 obs-now-playing-skins contributors
// Color tiles for the "Palette" list (classic theme palette) in the source properties.
// OBS property lists have no icon API, so this finds the list's QComboBox when it is shown (its
// items carry exactly the kPalette values as data) and sets an icon on each item.
#include "core/overlay-url.hpp"
#include "plugin.hpp"

#include <QApplication>
#include <QComboBox>
#include <QEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>

#include <iterator>

namespace nowplaying {

// The card color (kPaletteCards) with the accent (kPaletteAccents) in the top-left half.
static QIcon palette_icon(const QColor &accent, const QColor &bg, int size, qreal dpr)
{
	QPixmap pm(int(size * dpr), int(size * dpr));
	pm.setDevicePixelRatio(dpr);
	pm.fill(Qt::transparent);
	QPainter p(&pm);
	p.setRenderHint(QPainter::Antialiasing);
	QPainterPath clip;
	clip.addRoundedRect(QRectF(0, 0, size, size), size * .22, size * .22);
	p.setClipPath(clip);
	p.fillRect(QRectF(0, 0, size, size), bg);
	QPolygonF tri;
	tri << QPointF(0, 0) << QPointF(size, 0) << QPointF(0, size);
	p.setPen(Qt::NoPen);
	p.setBrush(accent);
	p.drawPolygon(tri);
	return QIcon(pm);
}

static bool is_palette_combo(const QComboBox *c)
{
	if (c->count() != int(std::size(kPalette)))
		return false;
	for (int i = 0; i < c->count(); i++)
		if (c->itemData(i).toString() != QString::fromUtf8(kPalette[i]))
			return false;
	return true;
}

class PaletteIconDecorator : public QObject {
public:
	using QObject::QObject;

protected:
	bool eventFilter(QObject *obj, QEvent *ev) override
	{
		if (ev->type() == QEvent::Show) {
			auto *c = qobject_cast<QComboBox *>(obj);
			if (c && is_palette_combo(c)) {
				int size = c->fontMetrics().height();
				c->setIconSize(QSize(size, size));
				for (int i = 0; i < c->count(); i++)
					c->setItemIcon(i, palette_icon(QColor(kPaletteAccents[i]),
								       QColor(kPaletteCards[i]), size,
								       c->devicePixelRatioF()));
			}
		}
		return false;
	}
};

void register_palette_icons()
{
	if (qApp)
		qApp->installEventFilter(new PaletteIconDecorator(qApp));
}

} // namespace nowplaying
