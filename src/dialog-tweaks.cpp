// Takes the Defaults button off OBS's properties dialog for OBSPETS sources. OBS puts it on every
// source's dialog, and for a pet it wipes everything (its character, names, rewards, reactions)
// behind a single "are you sure". Resetting is on the settings page instead ("Reset settings…",
// behind typing the source's name). The only Qt in the plugin.
#include "dialog-tweaks.hpp"

#include <obs-module.h>

#include <QAbstractButton>
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QEvent>
#include <QLabel>
#include <QPointer>
#include <QTimer>

namespace obspet {

// in every OBSPETS source's properties (the account label), so its dialog can be told from others
const char *const DIALOG_MARK = "<!--obspet-props-->";

// true once it's taken the button off (false: not an OBSPETS source's dialog, or OBS hasn't put its
// properties in yet)
static bool tweak(QDialog *dlg)
{
	bool ours = false;
	for (QLabel *l : dlg->findChildren<QLabel *>())
		if (l->text().contains(DIALOG_MARK)) {
			ours = true;
			break;
		}
	if (!ours)
		return false;
	// OBS 33: its own button, "defaultsButton". OBS 31: the button box's RestoreDefaults (ResetRole).
	for (QAbstractButton *b : dlg->findChildren<QAbstractButton *>()) {
		auto *box = qobject_cast<QDialogButtonBox *>(b->parent());
		if (b->objectName() == "defaultsButton" || (box && box->buttonRole(b) == QDialogButtonBox::ResetRole)) {
			b->hide();
			b->setEnabled(false);
		}
	}
	return true;
}

// looks again every 100 ms, for 3 s (OBS puts the properties in a moment after it shows the dialog)
static void tweak_soon(QDialog *dlg, int tries)
{
	QPointer<QDialog> d(dlg);
	QTimer::singleShot(100, qApp, [d, tries] {
		if (d && !tweak(d) && tries > 0)
			tweak_soon(d, tries - 1);
	});
}

// Looks at each properties dialog as it shows: OBS has built what's in it by then.
class ShowWatch : public QObject {
public:
	using QObject::QObject;
	bool eventFilter(QObject *o, QEvent *e) override
	{
		if (e->type() == QEvent::Show && o->isWidgetType() && o->objectName() == "OBSBasicProperties")
			if (auto *dlg = qobject_cast<QDialog *>(o))
				if (!tweak(dlg))
					tweak_soon(dlg, 30);
		return false;
	}
};

static ShowWatch *watch = nullptr;

void watch_properties_dialogs()
{
	obs_queue_task(
		OBS_TASK_UI,
		[](void *) {
			if (!qApp || watch)
				return;
			watch = new ShowWatch(qApp);
			qApp->installEventFilter(watch);
		},
		nullptr, false);
}

void unwatch_properties_dialogs()
{
	// (on the UI thread, as OBS unloads modules: before Qt goes, while this code is still loaded)
	if (watch && qApp) {
		qApp->removeEventFilter(watch);
		delete watch;
	}
	watch = nullptr;
}

} // namespace obspet
