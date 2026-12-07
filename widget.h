#ifndef WIDGET_H
#define WIDGET_H

#include <QWidget>
#include <QSerialPort>                              //Qt串口通信核心类
#include <QSerialPortInfo>                          //Qt串口信息扫描类
#include <QtCharts>                                 //图表类相关
#include <QMutex>                                   //线程互斥锁（新增）

QT_BEGIN_NAMESPACE
namespace Ui {
class Widget;
}
QT_END_NAMESPACE

class Widget : public QWidget
{
    Q_OBJECT

public:
    Widget(QWidget *parent = nullptr);
    ~Widget();

private slots:

    /*============================串口相关槽函数==========================*/
    void on_openBt_clicked();
    void on_openBt_1_clicked();
    void on_closeBt_clicked();
    void on_closeBt_1_clicked();
    void serial_ready_read_slots();
    void on_DataFrameMode_checkStateChanged(const Qt::CheckState &arg1);

    /*============================数据发送槽函数==========================*/
    void on_TimeSendMode_checkStateChanged(const Qt::CheckState &arg1);
    void on_TextSendRxBt_clicked();

    /*============================UI辅助槽函数==========================*/
    void on_ClearTextTxBt_clicked();
    void on_ClearTextRxBt_clicked();
    void on_ClearChartRxBt_clicked();
    void on_ClearChartChangeBt_clicked();
    void on_ClearChartBt_clicked();
    void on_clearAllBt_clicked();
    void on_clearAllBt_1_clicked();
    void on_refreshBt_1_clicked();
    void on_refreshBt_clicked();

    /*============================图表显示辅助槽函数==========================*/
    void on_YmaxCount_valueChanged(double arg1);
    void on_YminCount_valueChanged(double arg1);
    void on_ChartMode_checkStateChanged(const Qt::CheckState &arg1);
    void on_XrangeCount_valueChanged(int arg1);

private:
    Ui::Widget *ui;

    /*============================串口相关变量==========================*/
    QSerialPort *serialport;

    /*============================数据接收变量==========================*/
    QByteArray RX_buf;
    QString Rx_str="[接收]";
    int rx_count=0;
    QByteArray datahead;
    QByteArray datatail;
    int dataFormLen=4;
    int dataForm_flag=0;

    /*============================数据发送变量==========================*/
    int tx_count=0;
    int Tx_time_flag=0;

    /*============================时钟相关变量==========================*/
    int timer_1_id;

    /*============================图表相关变量==========================*/
    QChart *chart;                 //图表
    QValueAxis *axisX;             //X轴
    QValueAxis *axisY;             //Y轴
    int chart_flag=0;              //图表模式标志
    int chart_updata_flag=0;       //图表更新标志
    QLineSeries *Series;           //折线
    QVector<QPointF> datasPoints;  //储存坐标数据（X,Y）
    int chart_count=0;             //图表更新计时
    int Xrange=100;                //X轴长度
    uint32_t xNew=0;               //点最新值

    /*============================游标采样变量==========================*/
    QLineSeries *cursorX;          //游标X
    QLineSeries *cursorY;          //游标Y
    double  cur_cursor_X=0;        //当前游标x
    double  cur_cursor_Y=0;        //当前游标y
    quint8  get_cursor_flag=0;     //采集步骤标志
    double  first_cursor_X=0;      //第一次采样x
    double  first_cursor_Y=0;      //第一次采样y
    double  next_cursor_X=0;       //第二次采样x
    double  next_cursor_Y=0;       //第二次采样y

private:

    /*============================串口相关函数==========================*/
    void Serial_Scan();
    void Serial_Set();
    void Serial_ProSet();

    /*============================数据处理函数==========================*/
    void DataProc_common();
    void DataProc_format();
    bool data_check(QByteArray frame);

    /*============================数据转换函数==========================*/
    quint8 make8_le(QByteArray frame);
    quint16 make16_le(QByteArray frame);
    quint32 make32_le(QByteArray frame);
    int makeint_le(QByteArray frame);
    float makefloat_le(QByteArray frame);
    double makedouble_le(QByteArray frame);

    /*============================数据发送函数==========================*/
    void Tx_data_Once();
    void Tx_data_time();

    /*============================图表相关函数==========================*/
    void Chart_Init();
    void Update_data_Chart(double valid_data);
    void Chart_Mode(QByteArray frame);
    void Updta_Chart();

    /*============================游标采样函数==========================*/
    void Cursor_Move(QObject *watched, QEvent *event);
    void get_change();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void timerEvent(QTimerEvent *event)override;
};
#endif // WIDGET_H
