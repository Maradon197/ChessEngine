#include "FlightSchoolDialog.hpp"

#include "RheaVersion.hpp"

#include <set>
#include <string>

#include <QCloseEvent>
#include <QDesktopServices>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

#include "FlightSchool.hpp"
#include "GuiTypes.hpp"

namespace {
	constexpr int ID_ROLE = Qt::UserRole;	//check id on the leaf items, empty on categories
	const char* const SETTINGS_GROUP = "flightSchool";
}

QString FlightSchoolDialog::reportRoot() {
	return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/flight-school";
}

FlightSchoolDialog::FlightSchoolDialog(int quiescenceDepth, QWidget* parent) : QDialog(parent) {
	setWindowTitle(tr("Flight School · %1").arg(QString::fromStdString(rhea::getFullName())));
	setMinimumWidth(460);

	auto* layout = new QVBoxLayout(this);
	auto* intro = new QLabel(tr("%1's test suite. Tick a category to run all of its checks, or open it to pick single ones. "
		"Timings are most accurate while the engine isn't analysing at the same time.").arg(rhea::NAME), this);
	intro->setWordWrap(true);
	layout->addWidget(intro);

	//categories with their checks; a category's box follows its children (all / some / none)
	tree = new QTreeWidget(this);
	tree->setHeaderHidden(true);
	tree->setColumnCount(1);
	tree->setRootIsDecorated(true);
	tree->setUniformRowHeights(true);
	tree->setMinimumHeight(190);
	for (const std::string& category : flightschool::listCategories()) {
		auto* categoryItem = new QTreeWidgetItem(tree, { QString::fromStdString(category) });
		categoryItem->setFlags(categoryItem->flags() | Qt::ItemIsUserCheckable | Qt::ItemIsAutoTristate);
		QFont bold = categoryItem->font(0);
		bold.setBold(true);
		categoryItem->setFont(0, bold);
		for (const flightschool::CheckInfo& check : flightschool::listChecks()) {
			if (check.category != category) continue;
			auto* item = new QTreeWidgetItem(categoryItem, { QString::fromStdString(check.title) });
			item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
			item->setCheckState(0, check.defaultOn ? Qt::Checked : Qt::Unchecked);
			item->setData(0, ID_ROLE, QString::fromStdString(check.id));
			item->setToolTip(0, QString::fromStdString(check.description));
		}
	}
	tree->collapseAll();
	layout->addWidget(tree, 1);

	//limits
	auto* form = new QFormLayout();
	capBox = new QDoubleSpinBox(this);
	capBox->setRange(0.1, 120.0);
	capBox->setSingleStep(0.5);
	capBox->setDecimals(1);
	capBox->setSuffix(tr(" s"));
	capBox->setValue(2.0);
	capBox->setToolTip(tr("Thinking time of one search: each benchmark position gets one iterative deepening search, at most this long."));
	form->addRow(tr("Max. time per search"), capBox);
	depthBox = new QSpinBox(this);
	depthBox->setRange(1, 30);
	depthBox->setValue(8);
	depthBox->setToolTip(tr("No search of Flight School goes deeper than this"));
	form->addRow(tr("Max. search depth"), depthBox);
	quiescenceBox = new QSpinBox(this);
	quiescenceBox->setRange(MIN_QUIESCENCE_DEPTH, MAX_QUIESCENCE_DEPTH);
	quiescenceBox->setValue(quiescenceDepth);
	quiescenceBox->setToolTip(tr("Plies of captures behind the horizon, 0 = off (starts at the analysis setting)"));
	form->addRow(tr("Quiescence depth"), quiescenceBox);
	layout->addLayout(form);

	progress = new QProgressBar(this);
	progress->setRange(0, 1000);
	progress->setTextVisible(false);
	progress->setMaximumHeight(6);
	progress->hide();
	layout->addWidget(progress);
	statusLabel = new QLabel(this);
	statusLabel->setWordWrap(true);
	statusLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
	layout->addWidget(statusLabel);

	auto* buttons = new QHBoxLayout();
	folderButton = new QPushButton(tr("Reports folder"), this);
	reportButton = new QPushButton(tr("Open report"), this);
	quickButton = new QPushButton(tr("Quick test"), this);
	quickButton->setToolTip(tr("Short report: perft, move ordering, tree shape, where time goes (the ticks above don't matter)"));
	launchButton = new QPushButton(tr("Launch"), this);
	launchButton->setDefault(true);
	buttons->addWidget(folderButton);
	buttons->addStretch(1);
	buttons->addWidget(reportButton);
	buttons->addWidget(quickButton);
	buttons->addWidget(launchButton);
	layout->addLayout(buttons);

	loadSettings();
	//the last report from an earlier session, if there is one
	const QString latest = reportRoot() + "/latest.html";
	if (QFileInfo::exists(latest)) lastReport = latest;
	reportButton->setEnabled(!lastReport.isEmpty());

	connect(tree, &QTreeWidget::itemChanged, this, [this] { updateLaunchButton(); });
	connect(launchButton, &QPushButton::clicked, this, [this] {
		if (running) {
			cancelRequested = true;
			launchButton->setEnabled(false);
			statusLabel->setText(tr("Stopping after the current step..."));
		} else {
			launch(false);
		}
	});
	connect(quickButton, &QPushButton::clicked, this, [this] { launch(true); });
	connect(reportButton, &QPushButton::clicked, this, [this] {
		if (!lastReport.isEmpty()) QDesktopServices::openUrl(QUrl::fromLocalFile(lastReport));
	});
	connect(folderButton, &QPushButton::clicked, this, [] {
		QDir().mkpath(reportRoot());
		QDesktopServices::openUrl(QUrl::fromLocalFile(reportRoot()));
	});
	updateLaunchButton();
}

FlightSchoolDialog::~FlightSchoolDialog() {
	cancelRequested = true;
	if (worker.joinable()) worker.join();
}

//closing only hides the dialog: a running flight carries on in the background and the dialog shows it again when
//reopened; it is cancelled when the app quits (destructor)
void FlightSchoolDialog::closeEvent(QCloseEvent* event) {
	saveSettings();
	event->accept();
}

void FlightSchoolDialog::updateLaunchButton() {
	if (running) return;
	bool any = false;
	for (int c = 0; c < tree->topLevelItemCount() && !any; ++c) any = tree->topLevelItem(c)->checkState(0) != Qt::Unchecked;
	launchButton->setEnabled(any);
}

void FlightSchoolDialog::setRunning(bool isRunning) {
	running = isRunning;
	tree->setEnabled(!isRunning);
	capBox->setEnabled(!isRunning);
	depthBox->setEnabled(!isRunning);
	quiescenceBox->setEnabled(!isRunning);
	progress->setVisible(isRunning);
	launchButton->setText(isRunning ? tr("Cancel") : tr("Launch"));
	quickButton->setEnabled(!isRunning);
	launchButton->setEnabled(true);
	if (!isRunning) updateLaunchButton();
}

void FlightSchoolDialog::launch(bool quick) {
	if (worker.joinable()) worker.join();	//the previous run is over already
	saveSettings();

	std::set<std::string> checks;
	for (int c = 0; c < tree->topLevelItemCount(); ++c) {
		QTreeWidgetItem* category = tree->topLevelItem(c);
		for (int i = 0; i < category->childCount(); ++i)
			if (category->child(i)->checkState(0) == Qt::Checked)
				checks.insert(category->child(i)->data(0, ID_ROLE).toString().toStdString());
	}
	if (checks.empty() && !quick) return;

	const long long capMs = static_cast<long long>(capBox->value() * 1000);
	const int depth = depthBox->value();
	const int quiescence = quiescenceBox->value();
	const std::string root = QDir::toNativeSeparators(reportRoot()).toStdString();
	QDir().mkpath(reportRoot());

	cancelRequested = false;
	setRunning(true);
	progress->setValue(0);
	statusLabel->setText(tr("Taking off..."));

	QPointer<FlightSchoolDialog> self(this);
	worker = std::thread([this, self, checks, quick, capMs, depth, quiescence, root] {
		flightschool::Options options;
		options.checks = checks;
		options.quick = quick;
		options.searchTimeCapMs = capMs;
		options.maxSearchDepth = depth;
		options.quiescenceDepth = quiescence;
		options.reportRoot = root;
		options.cancel = &cancelRequested;
		options.progress = [self](const std::string& message, double fraction) {
			QMetaObject::invokeMethod(self, [self, text = QString::fromStdString(message), fraction] {
				if (!self) return;
				self->statusLabel->setText(text);
				self->progress->setValue(static_cast<int>(fraction * 1000));
			}, Qt::QueuedConnection);
		};
		const flightschool::RunOutput output = flightschool::run(options);
		int failed = 0, warned = 0;
		for (const flightschool::CheckResult& result : output.results) {
			if (result.status == flightschool::Status::FAIL) ++failed;
			if (result.status == flightschool::Status::WARN) ++warned;
		}
		QMetaObject::invokeMethod(self, [self, html = QString::fromStdString(output.htmlPath), failed, warned, cancelled = output.info.cancelled] {
			if (self) self->finished(html, failed, warned, cancelled);
		}, Qt::QueuedConnection);
	});
}

void FlightSchoolDialog::finished(const QString& htmlPath, int failed, int warned, bool cancelled) {
	setRunning(false);
	lastReport = htmlPath;
	reportButton->setEnabled(true);
	QString text;
	if (cancelled) text = tr("Cancelled. ");
	if (failed) text += tr("%n check(s) failed", nullptr, failed);
	else text += tr("Nothing failed");
	if (warned) text += tr(", %n warning(s)", nullptr, warned);
	statusLabel->setText(text + ".");
	if (!cancelled) QDesktopServices::openUrl(QUrl::fromLocalFile(htmlPath));
}

void FlightSchoolDialog::saveSettings() const {
	QSettings settings(SETTINGS_ORGANIZATION, SETTINGS_APPLICATION);
	settings.beginGroup(SETTINGS_GROUP);
	settings.setValue("capSeconds", capBox->value());
	settings.setValue("maxDepth", depthBox->value());
	QStringList off;
	for (int c = 0; c < tree->topLevelItemCount(); ++c) {
		QTreeWidgetItem* category = tree->topLevelItem(c);
		for (int i = 0; i < category->childCount(); ++i)
			if (category->child(i)->checkState(0) == Qt::Unchecked) off << category->child(i)->data(0, ID_ROLE).toString();
	}
	settings.setValue("uncheckedChecks", off);	//stored as "off" so checks added later start ticked
	settings.endGroup();
}

void FlightSchoolDialog::loadSettings() {
	QSettings settings(SETTINGS_ORGANIZATION, SETTINGS_APPLICATION);
	settings.beginGroup(SETTINGS_GROUP);
	capBox->setValue(settings.value("capSeconds", capBox->value()).toDouble());
	depthBox->setValue(settings.value("maxDepth", depthBox->value()).toInt());
	if (settings.contains("uncheckedChecks")) {
		const QStringList off = settings.value("uncheckedChecks").toStringList();
		for (int c = 0; c < tree->topLevelItemCount(); ++c) {
			QTreeWidgetItem* category = tree->topLevelItem(c);
			for (int i = 0; i < category->childCount(); ++i) {
				QTreeWidgetItem* item = category->child(i);
				item->setCheckState(0, off.contains(item->data(0, ID_ROLE).toString()) ? Qt::Unchecked : Qt::Checked);
			}
		}
	}
	settings.endGroup();
}
