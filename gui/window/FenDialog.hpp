#ifndef FENDIALOG_HPP
#define FENDIALOG_HPP

#include <optional>

#include <QDialog>

#include "DataTypes.hpp"

class QLabel;
class QLineEdit;

//asks for a FEN and only closes with a position the engine can work with
class FenDialog : public QDialog {
	Q_OBJECT

public:
	static std::optional<Position> askForPosition(QWidget* parent);	//nullopt: cancelled

private:
	explicit FenDialog(QWidget* parent);

	void tryAccept();

	QLineEdit* input = nullptr;
	QLabel* error = nullptr;
	Position position{};
};

#endif
