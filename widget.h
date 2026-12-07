#ifndef WIDGET_H
#define WIDGET_H

#include <QWidget>
#include <QSerialPort>
#include <QTimer>
#include <QElapsedTimer>

#include "bytecodec.h"
#include "frameprotocol.h"
#include "wavechart.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class Widget;
}
QT_END_NAMESPACE

class QMouseEvent;

/*==============================================================================
 * Widget —— 界面编排层
 *
 * 只负责三件事：
 *   1. 把界面上的控件状态翻译成 core/ 模块的入参
 *   2. 把 core/ 模块的输出写回界面
 *   3. 维护界面的模式标志（定时发送 / 数据帧 / 绘图）
 *
 * 串口参数拼装、帧协议解析、图表渲染都已下沉到 core/ 下的独立模块。
 *============================================================================*/
class Widget : public QWidget
{
    Q_OBJECT

public:
    explicit Widget(QWidget *parent = nullptr);
    ~Widget() override;

private slots:

    /*==================== 串口控制（on_xxx 由 connectSlotsByName 自动连接）====================*/
    void on_openBt_clicked();
    void on_openBt_1_clicked();
    void on_closeBt_clicked();
    void on_closeBt_1_clicked();
    void on_refreshBt_clicked();
    void on_refreshBt_1_clicked();

    /*============================ 数据发送 ============================*/
    void on_TextSendRxBt_clicked();
    void on_TimeSendMode_checkStateChanged(const Qt::CheckState &arg1);

    /*============================ 模式切换 ============================*/
    void on_DataFrameMode_checkStateChanged(const Qt::CheckState &arg1);
    void on_ChartMode_checkStateChanged(const Qt::CheckState &arg1);

    /*============================ 图表设置 ============================*/
    void on_XrangeCount_valueChanged(int arg1);
    void on_YmaxCount_valueChanged(double arg1);
    void on_YminCount_valueChanged(double arg1);

    /*============================ 界面清理 ============================*/
    void on_ClearTextTxBt_clicked();        // 按钮标题"清空接收区"：清 TextRxEdit
    void on_ClearTextRxBt_clicked();        // 按钮标题"清空发送区"：清 TextTxEdit
    void on_ClearChartBt_clicked();
    void on_ClearChartRxBt_clicked();
    void on_ClearChartChangeBt_clicked();
    void on_clearAllBt_clicked();
    void on_clearAllBt_1_clicked();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:

    /*============================ 串口 ================================*/
    void scanSerialPorts();
    void applySerialSettings();
    void applyFrameFormat();
    FrameFormat currentFrameFormat() const;
    void setFrameSettingsEnabled(bool enabled);
    void openSerial();
    void closeSerial();

    /*============================ 接收 ================================*/
    void onSerialReadyRead();
    void handlePlainData(const QByteArray &chunk);
    void handleFrames(const QByteArray &chunk);
    void reportFrameDrop();
    void flushRxText();

    /*============================ 发送 ================================*/
    bool sendText(bool timed);
    void onTxTimeout();
    void flushTxEcho();
    int  txIntervalMs() const;

    /*============================ 图表 ================================*/
    void refreshChart();
    void updateChartFromFrame(const QByteArray &frame);
    void updateCursor(QMouseEvent *event);
    void sampleCursor();

    /*============================ 清理 ================================*/
    void clearAllText();
    void resetAllState();

    /*============================ 成员 ================================*/
    Ui::Widget  *ui = nullptr;
    QSerialPort *m_serial = nullptr;

    FrameParser m_parser;                   // 数据帧切帧器
    WaveChart   m_chart;                    // 实时波形视图

    QTimer m_rxFlushTimer;                  // 接收空闲超时 → 统一输出
    QTimer m_txTimer;                       // 定时发送计时（单次触发，精确模式）
    QTimer m_txEchoTimer;                   // 定时发送回显汇总
    QTimer m_chartTimer;                    // 图表刷新

    QString m_rxPending;                    // 已接收但尚未输出的文本
    QElapsedTimer m_txClock;                // 定时发送的绝对时间基准
    qint64  m_txNextDueMs = 0;              // 下一个应当发出的时隙（毫秒，相对 m_txClock）
    int     m_txEchoCount = 0;              // 本汇总周期内已发送的次数
    QString m_txEchoLastText;               // 本汇总周期内最近一次的报文文本
    bool m_timedSend  = false;              // 定时发送中
    bool m_frameMode  = false;              // 数据帧解析模式
    bool m_chartMode  = false;              // 绘图模式
    bool m_frameDropReported = false;       // 本轮乱码是否已提示过（收到好帧后复位）

    QPointF m_cursorPos;                    // 当前游标位置
    int     m_sampleStep = 0;               // 游标采样：0=等第一次 1=已采第一次
    QPointF m_firstSample;                  // 第一次采样坐标
};
#endif // WIDGET_H
