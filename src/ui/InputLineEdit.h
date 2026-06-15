#pragma once

#include <QLineEdit>
#include <QStringList>

/// A line edit for terminal input with command history (up/down arrows)
class InputLineEdit : public QLineEdit
{
    Q_OBJECT
public:
    explicit InputLineEdit(QWidget *parent = nullptr);

signals:
    void inputSubmitted(const QString &text);
    void interruptRequested(); // Ctrl+C

protected:
    void keyPressEvent(QKeyEvent *event) override;

private:
    QStringList m_history;
    int m_historyIndex = -1;
    QString m_currentInput;
};
