#ifndef INDEVELOPMENTSCREEN_HPP
#define INDEVELOPMENTSCREEN_HPP

#include <QString>
#include <QWidget>

class InDevelopmentScreen : public QWidget
{
    Q_OBJECT

public:
    explicit InDevelopmentScreen(
        const QString& sectionSummary,
        QWidget* parent = nullptr
    );

signals:
    void backRequested();
};

#endif
