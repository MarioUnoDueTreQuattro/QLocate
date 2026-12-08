#pragma once

#include <QComboBox>

class AutoWidthComboBox : public QComboBox
{
    Q_OBJECT

public:
    explicit AutoWidthComboBox(QWidget *parent = nullptr);

    void showPopup() override;
};