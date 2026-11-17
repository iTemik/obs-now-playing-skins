// Native Qt dock: source picker, current track, prev / play-pause / next.
// Only the streamer sees it; viewers see the overlay source.
#include "core/overlay-url.hpp"
#include "plugin.hpp"

#include <obs-frontend-api.h>
#include <obs-module.h>

#include <QButtonGroup>
#include <QComboBox>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QToolButton>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

#include <cstring>
#include <iterator>
#include <string>

namespace vkmusic {

static QString T(const char *key)
{
	return QString::fromUtf8(obs_module_text(key));
}

static constexpr const char *kSourceId = "vk_music_now_playing";

// A palette tile: the accent color in the top-left half, the tinted card background in the other
// (the same mix the overlay uses: 24 % accent over #0e1016).
static QIcon tint_icon(const QColor &accent, int size, qreal dpr)
{
	QColor base(0x0e, 0x10, 0x16);
	QColor bg(int(accent.red() * .24 + base.red() * .76), int(accent.green() * .24 + base.green() * .76),
		  int(accent.blue() * .24 + base.blue() * .76));
	QPixmap pm(int(size * dpr), int(size * dpr));
	pm.setDevicePixelRatio(dpr);
	pm.fill(Qt::transparent);
	QPainter p(&pm);
	p.setRenderHint(QPainter::Antialiasing);
	QPainterPath clip;
	clip.addRoundedRect(QRectF(0, 0, size, size), size * .2, size * .2);
	p.setClipPath(clip);
	p.fillRect(QRectF(0, 0, size, size), bg);
	QPolygonF tri;
	tri << QPointF(0, 0) << QPointF(size, 0) << QPointF(0, size);
	p.setPen(Qt::NoPen);
	p.setBrush(accent);
	p.drawPolygon(tri);
	return QIcon(pm);
}

// Calls fn for every "Music: now playing" source.
template<class F> static void for_each_music_source(F fn)
{
	obs_enum_sources(
		[](void *param, obs_source_t *src) {
			if (strcmp(obs_source_get_unversioned_id(src), kSourceId) == 0)
				(*static_cast<F *>(param))(src);
			return true;
		},
		&fn);
}

class MusicDock : public QWidget {
public:
	explicit MusicDock(QWidget *parent = nullptr) : QWidget(parent)
	{
		auto *root = new QVBoxLayout(this);

		auto *srcRow = new QHBoxLayout();
		srcRow->addWidget(new QLabel(T("Dock.Source"), this));
		source = new QComboBox(this);
		source->setToolTip(T("Dock.Source.Tip"));
		srcRow->addWidget(source, 1);
		root->addLayout(srcRow);
		connect(source, &QComboBox::activated, [this](int i) {
			if (State::get().set_mode(source->itemData(i).toString().toStdString()))
				save_settings();
		});

		title = new QLabel("—", this);
		QFont f = title->font();
		f.setBold(true);
		f.setPointSizeF(f.pointSizeF() * 1.15);
		title->setFont(f);
		title->setWordWrap(true);
		artist = new QLabel(T("Dock.NothingPlaying"), this);
		artist->setWordWrap(true);
		root->addWidget(title);
		root->addWidget(artist);

		auto *buttons = new QHBoxLayout();
		auto *prev = new QPushButton(QString::fromUtf8("⏮"), this);
		toggle = new QPushButton(QString::fromUtf8("⏯"), this);
		auto *next = new QPushButton(QString::fromUtf8("⏭"), this);
		prev->setToolTip(T("Dock.Prev"));
		toggle->setToolTip(T("Dock.Toggle"));
		next->setToolTip(T("Dock.Next"));
		for (auto *b : {prev, toggle, next}) {
			b->setMinimumHeight(32);
			buttons->addWidget(b);
		}
		root->addLayout(buttons);

		// Palette of the classic theme, as tiles (OBS property lists cannot show color icons).
		auto *palRow = new QHBoxLayout();
		palRow->setSpacing(6);
		palRow->addWidget(new QLabel(T("Dock.Palette"), this));
		tints = new QButtonGroup(this);
		tints->setExclusive(true);
		qreal dpr = devicePixelRatioF();
		for (size_t i = 0; i < std::size(kTints); i++) {
			auto *b = new QToolButton(this);
			b->setCheckable(true);
			b->setAutoRaise(true);
			b->setIcon(tint_icon(QColor(kTintColors[i]), 22, dpr));
			b->setIconSize(QSize(22, 22));
			b->setToolTip(T((std::string("Source.Tint.") + kTints[i]).c_str()));
			b->setStyleSheet(
				"QToolButton { border: 2px solid transparent; border-radius: 6px; padding: 1px; }"
				"QToolButton:checked { border-color: palette(highlight); }");
			tints->addButton(b, int(i));
			palRow->addWidget(b);
		}
		palRow->addStretch(1);
		root->addLayout(palRow);
		auto *palHint = new QLabel(T("Dock.Palette.Hint"), this);
		palHint->setWordWrap(true);
		QFont hf = palHint->font();
		hf.setPointSizeF(hf.pointSizeF() * .9);
		palHint->setFont(hf);
		palHint->setEnabled(false);
		root->addWidget(palHint);
		connect(tints, &QButtonGroup::idClicked, [](int id) {
			const char *tint = kTints[id];
			for_each_music_source([tint](obs_source_t *src) {
				obs_data_t *s = obs_source_get_settings(src);
				obs_data_set_string(s, "tint", tint);
				obs_source_update(src, s);
				obs_data_release(s);
			});
		});
		connect(prev, &QPushButton::clicked, [] { State::get().push_command(Command::Prev); });
		connect(toggle, &QPushButton::clicked, [] { State::get().push_command(Command::Toggle); });
		connect(next, &QPushButton::clicked, [] { State::get().push_command(Command::Next); });
		root->addStretch(1);

		auto *timer = new QTimer(this);
		connect(timer, &QTimer::timeout, [this] { refresh(); });
		timer->start(500);
		refresh();
	}

private:
	QLabel *title, *artist;
	QPushButton *toggle;
	QComboBox *source;
	QButtonGroup *tints;

	// Marks the tile of the color the sources use (the first one found).
	void refresh_palette()
	{
		std::string tint;
		for_each_music_source([&tint](obs_source_t *src) {
			if (!tint.empty())
				return;
			obs_data_t *s = obs_source_get_settings(src);
			tint = obs_data_get_string(s, "tint");
			obs_data_release(s);
		});
		if (tint.empty())
			tint = "blue";
		for (size_t i = 0; i < std::size(kTints); i++)
			if (tint == kTints[i] && !tints->button(int(i))->isChecked())
				tints->button(int(i))->setChecked(true);
	}

	// Rebuild the list only when the set of players changes, so an open popup is not reset.
	void refresh_sources()
	{
		std::string mode = State::get().mode();
		QStringList ids{"auto"};
		QStringList names{T("Dock.Source.Auto")};
		bool pinned_seen = mode == "auto";
		for (auto &[id, app] : State::get().players()) {
			ids << QString::fromStdString(id);
			names << QString::fromStdString(app.empty() ? id : app);
			if (id == mode)
				pinned_seen = true;
		}
		if (!pinned_seen) { // pinned player is closed right now: keep it selectable
			ids << QString::fromStdString(mode);
			names << QString::fromStdString(mode.rfind("sys:", 0) == 0 ? mode.substr(4) : mode) + " — " +
					 T("Dock.Source.NotRunning");
		}

		bool same = source->count() == ids.size();
		for (int i = 0; same && i < ids.size(); i++)
			same = source->itemData(i).toString() == ids[i] && source->itemText(i) == names[i];
		if (!same) {
			QSignalBlocker block(source);
			source->clear();
			for (int i = 0; i < ids.size(); i++)
				source->addItem(names[i], ids[i]);
		}
		int idx = source->findData(QString::fromStdString(mode));
		if (idx >= 0 && idx != source->currentIndex()) {
			QSignalBlocker block(source);
			source->setCurrentIndex(idx);
		}
	}

	void refresh()
	{
		refresh_sources();
		refresh_palette();

		TrackInfo t = State::get().track();
		if (t.title.empty()) {
			title->setText("—");
			artist->setText(T("Dock.NothingPlaying"));
			toggle->setText(QString::fromUtf8("⏯"));
			return;
		}
		title->setText(QString::fromStdString(t.title));
		QString a = QString::fromStdString(t.artist);
		if (!t.service_name.empty())
			a += " · " + QString::fromStdString(t.service_name);
		else if (!t.app.empty())
			a += " · " + QString::fromStdString(t.app);
		if (t.status == "paused")
			a += " · " + T("Dock.Paused");
		artist->setText(a);
		toggle->setText(QString::fromUtf8(t.status == "playing" ? "⏸" : "▶"));
	}
};

void register_dock()
{
	auto *main = static_cast<QWidget *>(obs_frontend_get_main_window());
	auto *dock = new MusicDock(main);
	if (!obs_frontend_add_dock_by_id("vk-music-dock", obs_module_text("Dock.Title"), dock))
		delete dock;
}

} // namespace vkmusic
