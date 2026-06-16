#pragma once

#include <QWidget>

class QPlainTextEdit;
class QPushButton;
class QComboBox;

/// VS Code-style input panel with file attach, context, mode selector, and send
class InputPanel : public QWidget
{
    Q_OBJECT
public:
    explicit InputPanel(QWidget *parent = nullptr);

    void setVisible(bool visible) override;
    void setFocus();
    void applyThemeColors(const QColor &bg, const QColor &fg, const QColor &accent);

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;

signals:
    void inputSubmitted(const QString &text);
    void interruptRequested();
    void attachFileClicked();
    void contextClicked();
    void slashClicked();

private slots:
    void onSendClicked();

private:
    void setupUi();
    void adjustHeight();

    QPlainTextEdit *m_textEdit   = nullptr;
    QPushButton    *m_attachBtn  = nullptr;
    QPushButton    *m_contextBtn = nullptr;
    QPushButton    *m_slashBtn   = nullptr;
    QComboBox      *m_modeCombo  = nullptr;
    QPushButton    *m_sendBtn    = nullptr;
};
