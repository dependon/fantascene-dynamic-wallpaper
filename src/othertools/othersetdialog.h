#ifndef OTHERSETDIALOG_H
#define OTHERSETDIALOG_H

#include <QDialog>
#include <QColor>
#include <QList>

#include "runtime/layoutgeometry.h"

class QLabel;
class QPushButton;
class LayoutEditorWidget;

namespace Ui {
class OtherSetDialog;
}

class OtherSetDialog : public QDialog
{
    Q_OBJECT

public:
    explicit OtherSetDialog(QWidget *parent = nullptr, bool embedded = false);
    ~OtherSetDialog();

Q_SIGNALS:
    /** @brief 嵌入右侧显示区时请求返回主页 */
    void backRequested();

protected:
    /** @brief 嵌入模式下按 Esc 返回主页而不是隐藏页面 */
    void reject() override;
    void resizeEvent(QResizeEvent *event) override;

private Q_SLOTS:
    void on_closeBtn_clicked();

    void on_comboBoxFormat_currentTextChanged(const QString &arg1);

    //Date Tool
    void on_x_editingFinished();

    void on_y_editingFinished();

    void on_fontComboBox_currentTextChanged(const QString &arg1);

    void on_checkBoxTimeVisible_toggled(bool checked);

    void on_selectBtn_clicked();

    void on_fontSizeEdit_editingFinished();

    void on_trSlider_sliderReleased();


   //Cpu Tool
    void on_checkBoxCpuVisible_toggled(bool checked);

    void on_x_cpu_editingFinished();

    void on_y_cpu_editingFinished();

    void on_selectBtn_cpu_clicked();

    void on_trSlider_cpu_sliderReleased();

    void on_width_cpu_editingFinished();

    void on_height_cpu_editingFinished();

    void on_selectBtn_cpu_2_clicked();

    void on_selectBtn_cpu_3_clicked();

    //Memory tool

    void on_checkBoxMemoryVisible_toggled(bool checked);

    void on_x_memory_editingFinished();

    void on_y_memory_editingFinished();

    void on_selectBtn_memory_clicked();

    void on_trSlider_memory_sliderReleased();

    void on_width_memory_editingFinished();

    void on_height_memory_editingFinished();

    void on_selectBtn_memory_2_clicked();

    void on_selectBtn_memory_3_clicked();
    void on_checkBoxCardMode_toggled(bool checked);


    //NetWork tool

    void on_checkBoxNetworkVisible_toggled(bool checked);

    void on_x_network_editingFinished();

    void on_y_network_editingFinished();

    void on_selectBtn_networkUp_clicked();

    void on_selectBtn_networkDown_clicked();

    void on_trSlider_network_sliderReleased();

    void on_width_network_editingFinished();

    void on_height_network_editingFinished();
private:
    void applySwatch(QLabel *swatch, QLabel *hexLabel, const QColor &color);
    void refreshColorUi();
    void updateTransparencyLabels();

    void setupLayoutUi();
    void setupAudioUi();
    void refreshAudioUi();
    void refreshAudioInfoLabel();
    void refreshLayoutSummary();
    void applyOffsetEdit(LayoutGeometry::WidgetKind kind, bool horizontal, int value);
    void openLayoutEditor(LayoutGeometry::WidgetKind kind);
    void closeLayoutEditor();

    Ui::OtherSetDialog *ui;
    bool m_embedded{false};
    LayoutEditorWidget *m_layoutEditor{nullptr};
    QList<QWidget *> m_hiddenForEditor;
};

#endif // OTHERSETDIALOG_H
