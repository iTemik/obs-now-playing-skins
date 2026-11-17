// Native Qt dock: current track + prev / play-pause / next + search.
// Only the streamer sees it; viewers see the overlay source.
#include "state.hpp"

#include <obs-frontend-api.h>
#include <obs-module.h>

#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

namespace vkmusic {

static QString T(const char *key)
{
	return QString::fromUtf8(obs_module_text(key));
}

void open_userscript_page()
{
	QDesktopServices::openUrl(QUrl(QString("http://127.0.0.1:%1/vk-music-obs.user.js").arg(kPort)));
}

class MusicDock : public QWidget {
public:
	explicit MusicDock(QWidget *parent = nullptr) : QWidget(parent)
	{
		auto *root = new QVBoxLayout(this);

		auto *srcRow = new QHBoxLayout();
		srcRow->addWidget(new QLabel(T("Dock.Source"), this));
		source = new QComboBox(this);
		source->addItem(T("Dock.Source.Auto"), "auto");
		source->addItem(QString::fromUtf8("VK Музыка"), "vk");
		source->addItem(T("Dock.Source.Yandex"), "yandex");
		source->addItem("Spotify", "spotify");
		source->setToolTip(T("Dock.Source.Tip"));
		srcRow->addWidget(source, 1);
		root->addLayout(srcRow);
		connect(source, &QComboBox::currentIndexChanged, [this](int i) {
			if (!updating)
				State::get().set_mode(source->itemData(i).toString().toStdString());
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
		connect(prev, &QPushButton::clicked, [] { State::get().push_command("prev"); });
		connect(toggle, &QPushButton::clicked, [] { State::get().push_command("toggle"); });
		connect(next, &QPushButton::clicked, [] { State::get().push_command("next"); });

		auto *searchRow = new QHBoxLayout();
		search = new QLineEdit(this);
		search->setPlaceholderText(T("Dock.SearchPlaceholder"));
		auto *go = new QPushButton(T("Dock.Search"), this);
		searchRow->addWidget(search, 1);
		searchRow->addWidget(go);
		root->addLayout(searchRow);
		auto doSearch = [this] {
			QString q = search->text().trimmed();
			if (q.isEmpty())
				return;
			State::get().push_command("search", q.toStdString());
			search->selectAll();
		};
		connect(go, &QPushButton::clicked, doSearch);
		connect(search, &QLineEdit::returnPressed, doSearch);

#ifdef _WIN32
		systemMedia = new QCheckBox(T("Dock.SystemMedia"), this);
		systemMedia->setToolTip(T("Dock.SystemMedia.Tip"));
		systemMedia->setChecked(State::get().system_media());
		connect(systemMedia, &QCheckBox::toggled, [](bool on) { State::get().set_system_media(on); });
		root->addWidget(systemMedia);
#endif

		tabStatus = new QLabel(this);
		tabStatus->setTextFormat(Qt::RichText);
		tabStatus->setWordWrap(true);
		root->addWidget(tabStatus);

		auto *install = new QPushButton(T("InstallUserscript"), this);
		connect(install, &QPushButton::clicked, [] { open_userscript_page(); });
		root->addWidget(install);
		root->addStretch(1);

		auto *timer = new QTimer(this);
		connect(timer, &QTimer::timeout, [this] { refresh(); });
		timer->start(500);
		refresh();
	}

private:
	QLabel *title, *artist, *tabStatus;
	QPushButton *toggle;
	QLineEdit *search;
	QComboBox *source;
	QCheckBox *systemMedia = nullptr;
	bool updating = false;

	void refresh()
	{
		int idx = source->findData(QString::fromStdString(State::get().mode()));
		if (idx >= 0 && idx != source->currentIndex()) {
			updating = true; // mode may be changed via HTTP from the browser dock
			source->setCurrentIndex(idx);
			updating = false;
		}

		bool connected = false;
		TrackInfo t = State::get().track(&connected);
		if (t.title.empty()) {
			title->setText("—");
			artist->setText(T("Dock.NothingPlaying"));
			toggle->setText(QString::fromUtf8("⏯"));
		}
		tabStatus->setText(connected ? QString::fromUtf8("<span style='color:#3ccf7a'>●</span> ") +
						       T("Dock.TabConnected").toHtmlEscaped()
					     : QString::fromUtf8("<span style='color:#e5534b'>●</span> ") +
						       T("Dock.TabDisconnected").toHtmlEscaped());
		if (t.title.empty())
			return;
		title->setText(QString::fromStdString(t.title));
		QString a = QString::fromStdString(t.artist);
		if (!t.service_name.empty())
			a += " · " + QString::fromStdString(t.service_name);
		else if (!t.app.empty())
			a += " · " + QString::fromStdString(t.app);
		// Windows media sessions can play/pause/skip but cannot search; that needs the userscript.
		search->setEnabled(!t.native);
		search->setPlaceholderText(t.native ? T("Dock.SearchNeedsUserscript") : T("Dock.SearchPlaceholder"));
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

	obs_frontend_add_tools_menu_item(obs_module_text("InstallUserscript"), [](void *) { open_userscript_page(); },
					 nullptr);
}

} // namespace vkmusic
