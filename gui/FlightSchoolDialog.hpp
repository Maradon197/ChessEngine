#ifndef FLIGHTSCHOOLDIALOG_HPP
#define FLIGHTSCHOOLDIALOG_HPP

#include <atomic>
#include <thread>

#include <QDialog>
#include <QString>

class QLabel;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QDoubleSpinBox;
class QTreeWidget;
class QTreeWidgetItem;

//Launcher for Flight School (flightschool/ in the repo): pick checks by category or one by one, set the search limits,
//run it in a worker thread, open the HTML report afterwards. The same runs work without the GUI through the
//flightschool executable; reports land in the app data folder here, see reportRoot()
class FlightSchoolDialog : public QDialog {
	Q_OBJECT

public:
	explicit FlightSchoolDialog(int quiescenceDepth, QWidget* parent = nullptr);
	~FlightSchoolDialog() override;

	static QString reportRoot();	//%APPDATA%/ChessEngineGUI/flight-school on Windows

protected:
	void closeEvent(QCloseEvent* event) override;

private:
	void launch(bool quick);	//quick: the short report, ignores the ticked checks
	void finished(const QString& htmlPath, int failed, int warned, bool cancelled);
	void setRunning(bool running);
	void saveSettings() const;
	void loadSettings();
	void updateLaunchButton();

	QTreeWidget* tree = nullptr;
	QDoubleSpinBox* capBox = nullptr;
	QSpinBox* depthBox = nullptr;
	QSpinBox* quiescenceBox = nullptr;
	QProgressBar* progress = nullptr;
	QLabel* statusLabel = nullptr;
	QPushButton* launchButton = nullptr;
	QPushButton* quickButton = nullptr;
	QPushButton* reportButton = nullptr;
	QPushButton* folderButton = nullptr;

	std::thread worker;
	std::atomic<bool> cancelRequested{ false };
	bool running = false;
	QString lastReport;
};

#endif
