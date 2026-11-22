// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Artem
// Color tiles for the "Color" list (classic theme palette) in the source properties.
// OBS property lists have no icon API, so this finds the list's QComboBox when it is shown (its
// items carry exactly the kTints values as data) and sets an icon on each item.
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

// The accent color in the top-left half, the tinted card background in the other
// (the mix the overlay uses: kTintMix % accent over the tint's base, kTintBases).
static QIcon tint_icon(const QColor &accent, const QColor &base, int mix_percent, int size, qreal dpr)
{
	double m = mix_percent / 100.0;
	QColor bg(int(accent.red() * m + base.red() * (1 - m)), int(accent.green() * m + base.green() * (1 - m)),
		  int(accent.blue() * m + base.blue() * (1 - m)));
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

static bool is_tint_combo(const QComboBox *c)
{
	if (c->count() != int(std::size(kTints)))
		return false;
	for (int i = 0; i < c->count(); i++)
		if (c->itemData(i).toString() != QString::fromUtf8(kTints[i]))
			return false;
	return true;
}

class TintIconDecorator : public QObject {
public:
	using QObject::QObject;

protected:
	bool eventFilter(QObject *obj, QEvent *ev) override
	{
		if (ev->type() == QEvent::Show) {
			auto *c = qobject_cast<QComboBox *>(obj);
			if (c && is_tint_combo(c)) {
				int size = c->fontMetrics().height();
				c->setIconSize(QSize(size, size));
				for (int i = 0; i < c->count(); i++)
					c->setItemIcon(i,
						       tint_icon(QColor(kTintColors[i]), QColor(kTintBases[i]), kTintMix[i],
								 size, c->devicePixelRatioF()));
			}
		}
		return false;
	}
};

void register_tint_icons()
{
	if (qApp)
		qApp->installEventFilter(new TintIconDecorator(qApp));
}

} // namespace nowplaying
