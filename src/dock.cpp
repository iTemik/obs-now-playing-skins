// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 obs-now-playing-skins contributors
// Native Qt dock: player choice, current track, prev / play-pause / next.
// Only the streamer sees it; viewers see the overlay source.
#include "plugin.hpp"

#include <obs-frontend-api.h>
#include <obs-module.h>

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidget>

namespace nowplaying {

static QString T(const char *key)
{
	return QString::fromUtf8(obs_module_text(key));
}

// A player in the lists: its app name, or its id while the app is not known.
static QString player_label(const std::string &id, const std::string &app)
{
	return QString::fromStdString(app.empty() ? id : app);
}

class MusicDock : public QWidget {
public:
	explicit MusicDock(QWidget *parent = nullptr) : QWidget(parent)
	{
		auto *root = new QVBoxLayout(this);

		auto *srcRow = new QHBoxLayout();
		srcRow->addWidget(new QLabel(T("Dock.Player"), this));
		player = new QComboBox(this);
		player->setToolTip(T("Dock.Player.Tip"));
		srcRow->addWidget(player, 1);
		// "Hide" menu: players ticked here are skipped by "Auto" (for example a browser with YouTube).
		auto *hide = new QToolButton(this);
		hide->setText(T("Dock.Hide"));
		hide->setToolTip(T("Dock.Hide.Tip"));
		hide->setPopupMode(QToolButton::InstantPopup);
		hideMenu = new QMenu(hide);
		hide->setMenu(hideMenu);
		connect(hideMenu, &QMenu::aboutToShow, [this] { fill_hide_menu(); });
		srcRow->addWidget(hide);
		root->addLayout(srcRow);
		connect(player, &QComboBox::activated, [this](int i) {
			if (State::get().set_player_choice(player->itemData(i).toString().toStdString()))
				save_settings();
		});

		title = new QLabel("—", this);
		QFont f = title->font();
		f.setBold(true);
		f.setPointSizeF(f.pointSizeF() * 1.15);
		title->setFont(f);
		title->setWordWrap(true);
		// Track texts come from any website or app: never let Qt read them as HTML.
		title->setTextFormat(Qt::PlainText);
		artist = new QLabel(T("Dock.NothingPlaying"), this);
		artist->setWordWrap(true);
		artist->setTextFormat(Qt::PlainText);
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
	QComboBox *player;
	QMenu *hideMenu;

	// Players seen now plus hidden ones that are not running, each a checkable item.
	void fill_hide_menu()
	{
		hideMenu->clear();
		std::vector<std::pair<std::string, std::string>> list = State::get().players();
		for (auto &id : State::get().hidden()) {
			bool seen = false;
			for (auto &p : list)
				seen = seen || p.first == id;
			if (!seen)
				list.emplace_back(id, player_id_app(id) + " — " +
							      obs_module_text("Dock.Player.NotRunning"));
		}
		if (list.empty()) {
			hideMenu->addAction(T("Dock.Hide.Empty"))->setEnabled(false);
			return;
		}
		for (auto &[id, app] : list) {
			QAction *a = hideMenu->addAction(player_label(id, app));
			a->setCheckable(true);
			a->setChecked(State::get().is_hidden(id));
			std::string pid = id;
			connect(a, &QAction::toggled, [pid](bool on) {
				if (State::get().set_hidden(pid, on))
					save_settings();
			});
		}
	}

	// Rebuild the list only when the set of players changes, so an open popup is not reset.
	void refresh_players()
	{
		std::string choice = State::get().player_choice();
		QStringList ids{"auto"};
		QStringList names{T("Dock.Player.Auto")};
		bool pinned_seen = choice == "auto";
		for (auto &[id, app] : State::get().players()) {
			ids << QString::fromStdString(id);
			QString name = player_label(id, app);
			if (State::get().is_hidden(id))
				name += " — " + T("Dock.Hide.Marked");
			names << name;
			if (id == choice)
				pinned_seen = true;
		}
		if (!pinned_seen) { // pinned player is closed right now: keep it selectable
			ids << QString::fromStdString(choice);
			names << QString::fromStdString(player_id_app(choice)) + " — " + T("Dock.Player.NotRunning");
		}

		bool same = player->count() == ids.size();
		for (int i = 0; same && i < ids.size(); i++)
			same = player->itemData(i).toString() == ids[i] && player->itemText(i) == names[i];
		if (!same) {
			QSignalBlocker block(player);
			player->clear();
			for (int i = 0; i < ids.size(); i++)
				player->addItem(names[i], ids[i]);
		}
		int idx = player->findData(QString::fromStdString(choice));
		if (idx >= 0 && idx != player->currentIndex()) {
			QSignalBlocker block(player);
			player->setCurrentIndex(idx);
		}
	}

	void refresh()
	{
		refresh_players();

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
	if (!obs_frontend_add_dock_by_id("now-playing-widget-dock", obs_module_text("Dock.Title"), dock))
		delete dock;
}

} // namespace nowplaying
