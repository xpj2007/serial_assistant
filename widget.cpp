#include "widget.h"
#include "./ui_widget.h"

#include <QMessageBox>
#include <QMouseEvent>
#include <QSerialPortInfo>

/*==============================================================================
 * 文件内常量与小工具
 *============================================================================*/
namespace {

/*============================ 时间与容量参数 ============================*/
constexpr int kRxFlushIntervalMs = 40;      // 接收空闲多久后统一输出
constexpr int kChartRefreshMs    = 40;      // 图表刷新周期
constexpr int kRxFlushMaxChars   = 999;     // 单次接收显示的最大字符数
constexpr int kMinAxisSpan       = 1;       // Y 轴允许的最小跨度
constexpr int kAxisSpanPadding   = 2;       // 自动拉开 Y 轴时额外留出的量

/*============================ 定时发送参数 ==============================*/
// 最小间隔由实测确定（115200 回环、7 字节帧、连续长跑）：
//   间隔 10ms / 20ms -> 达成率 99.9%
//   间隔  8ms        -> 99.9%
//   间隔  7ms        -> 100.0%（142.8 次/秒，连跑 15 秒零漂移）
//   间隔  6ms        -> 95.4%
//   间隔  5ms        -> 前 3 秒达标，之后衰减到 77%
//   间隔  2ms / 1ms  -> 27% / 14%，且写缓冲会卡顿
// 根因是 Windows 默认定时精度 15.6ms，小于该值时靠自适应补发；
// 而单次写入链路的可持续吞吐上限约 143 次/秒，所以 7ms 是既最快又稳的取值。
// 若要更高吞吐，只能改成 bytesWritten 驱动的流水线模式（实测可达 1667 次/秒）。
constexpr int kTxMinIntervalMs   = 7;       // 最小定时发送间隔（毫秒）
constexpr int kTxEchoIntervalMs  = 100;     // 高速发送时回显的汇总周期
constexpr int kTxMaxPendingBytes = 2048;    // 写缓冲背压阈值（115200 下约 180ms）
constexpr int kTxMaxBurstPerTick = 64;      // 单次唤醒最多补发的次数（防阻塞后狂补）
constexpr int kRxMaxTextBlocks   = 2000;    // 接收区保留的最大行数

/*============================ 界面固定文案 =============================*/
const char kRxPrefix[]      = "[接收]";
const char kTxPrefix[]      = "[发送]";
const char kTimedTxPrefix[] = "[定时发送]";

/*============================ 帧格式默认值 =============================*/
const char kDefaultHead[] = "AABB";
const char kDefaultTail[] = "CCDD";

/*============================ 下拉框文本 → 取值 对照表 ==================*/
struct NamedValue {
    const char *text;
    int value;
};

const NamedValue kBaudRateTable[] = {
    {"9600",   QSerialPort::Baud9600},
    {"19200",  QSerialPort::Baud19200},
    {"38400",  QSerialPort::Baud38400},
    {"57600",  QSerialPort::Baud57600},
    {"115200", QSerialPort::Baud115200},
};

const NamedValue kDataBitsTable[] = {
    {"8", QSerialPort::Data8},
    {"7", QSerialPort::Data7},
    {"6", QSerialPort::Data6},
    {"5", QSerialPort::Data5},
};

const NamedValue kParityTable[] = {
    {"None",  QSerialPort::NoParity},
    {"Even",  QSerialPort::EvenParity},
    {"Odd",   QSerialPort::OddParity},
    {"Mark",  QSerialPort::MarkParity},
    {"Space", QSerialPort::SpaceParity},
};

const NamedValue kStopBitsTable[] = {
    {"1",   QSerialPort::OneStop},
    {"1.5", QSerialPort::OneAndHalfStop},
    {"2",   QSerialPort::TwoStop},
};

const NamedValue kFlowControlTable[] = {
    {"无",   QSerialPort::NoFlowControl},
    {"硬件", QSerialPort::HardwareControl},
    {"软件", QSerialPort::SoftwareControl},
};

template <typename Table>
int lookupValue(const Table &table, const QString &text, int fallback)
{
    for (const NamedValue &entry : table) {
        if (text == QLatin1String(entry.text)) {
            return entry.value;
        }
    }
    return fallback;                        // 未识别的文本沿用默认值
}

QSerialPort::BaudRate toBaudRate(const QString &text)
{
    return static_cast<QSerialPort::BaudRate>(
        lookupValue(kBaudRateTable, text, QSerialPort::Baud115200));
}

QSerialPort::DataBits toDataBits(const QString &text)
{
    return static_cast<QSerialPort::DataBits>(
        lookupValue(kDataBitsTable, text, QSerialPort::Data8));
}

QSerialPort::Parity toParity(const QString &text)
{
    return static_cast<QSerialPort::Parity>(
        lookupValue(kParityTable, text, QSerialPort::NoParity));
}

QSerialPort::StopBits toStopBits(const QString &text)
{
    return static_cast<QSerialPort::StopBits>(
        lookupValue(kStopBitsTable, text, QSerialPort::OneStop));
}

QSerialPort::FlowControl toFlowControl(const QString &text)
{
    return static_cast<QSerialPort::FlowControl>(
        lookupValue(kFlowControlTable, text, QSerialPort::NoFlowControl));
}

/*============================ 坐标文本 =================================*/
QString pointText(const QPointF &point)
{
    return "(" + QString::number(point.x(), 'f', 2)
               + " , " + QString::number(point.y(), 'f', 2) + ")";
}

} // namespace

/*==============================================================================
 * 构造 / 析构
 *============================================================================*/
Widget::Widget(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::Widget)
{
    ui->setupUi(this);

    // 1.# 串口对象（父对象持有，随界面一起析构）
    m_serial = new QSerialPort(this);
    connect(m_serial, &QSerialPort::readyRead, this, &Widget::onSerialReadyRead);

    // 2.# 接收空闲输出：超时后把零散的数据包合并成一行显示
    m_rxFlushTimer.setSingleShot(true);
    m_rxFlushTimer.setInterval(kRxFlushIntervalMs);
    connect(&m_rxFlushTimer, &QTimer::timeout, this, &Widget::flushRxText);

    // 3.# 定时发送：单次触发 + 精确计时，到点发完再按间隔重新计时
    m_txTimer.setTimerType(Qt::PreciseTimer);
    m_txTimer.setSingleShot(true);
    connect(&m_txTimer, &QTimer::timeout, this, &Widget::onTxTimeout);

    // 3.1 高速发送时不再每帧一行回显，改为按周期汇总输出
    m_txEchoTimer.setInterval(kTxEchoIntervalMs);
    connect(&m_txEchoTimer, &QTimer::timeout, this, &Widget::flushTxEcho);

    // 4.# 图表刷新
    m_chartTimer.setInterval(kChartRefreshMs);
    connect(&m_chartTimer, &QTimer::timeout, this, &Widget::refreshChart);
    m_chartTimer.start();

    // 5.# 图表与鼠标游标
    m_chart.init(ui->waveView);
    ui->waveView->viewport()->installEventFilter(this);

    // 6.# 接收区限制行数：高速收发时避免文本无限增长拖慢界面
    ui->TextRxEdit->setMaximumBlockCount(kRxMaxTextBlocks);

    // 7.# 首次扫描可用串口
    scanSerialPorts();
}

Widget::~Widget()
{
    delete ui;
}

/*==============================================================================
 * 事件
 *============================================================================*/
bool Widget::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == ui->waveView->viewport()) {
        if (event->type() == QEvent::MouseMove) {
            updateCursor(static_cast<QMouseEvent *>(event));
        } else if (event->type() == QEvent::MouseButtonPress) {
            sampleCursor();
        }
    }
    return QWidget::eventFilter(watched, event);
}

/*==============================================================================
 * 串口
 *============================================================================*/
void Widget::scanSerialPorts()
{
    ui->serialCb->clear();

    QStringList ports;
    const QList<QSerialPortInfo> portInfos = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &info : portInfos) {
        ports << info.portName();
    }
    ui->serialCb->addItems(ports);
}

void Widget::applySerialSettings()
{
    m_serial->setPortName(ui->serialCb->currentText());
    m_serial->setBaudRate(toBaudRate(ui->baudrateCb->currentText()));
    m_serial->setDataBits(toDataBits(ui->databitCb->currentText()));
    m_serial->setParity(toParity(ui->checkbitCb->currentText()));
    m_serial->setStopBits(toStopBits(ui->stopbitCb->currentText()));
    m_serial->setFlowControl(toFlowControl(ui->flowctrCb->currentText()));
}

FrameFormat Widget::currentFrameFormat() const
{
    FrameFormat format;

    // 1.# 包头 / 包尾：去掉空格后按十六进制解析
    QString head = ui->dataHeadEdit->text();
    head.remove(QLatin1Char(' '));
    format.head = QByteArray::fromHex(head.toUtf8());

    QString tail = ui->dataTailEdit->text();
    tail.remove(QLatin1Char(' '));
    format.tail = QByteArray::fromHex(tail.toUtf8());

    // 2.# 有效数据长度与校验方式
    format.dataLength = ui->dataCount->value();
    format.checksum = (ui->dataCheckCb->currentText() == "异或校验")
                          ? ChecksumMode::Xor
                          : ChecksumMode::Sum;
    return format;
}

void Widget::applyFrameFormat()
{
    FrameFormat format = currentFrameFormat();

    // 用户把包头/包尾清空时回退到默认值，并同步回界面
    if (format.head.isEmpty()) {
        format.head = QByteArray::fromHex(kDefaultHead);
        ui->dataHeadEdit->setText("AA BB");
    }
    if (format.tail.isEmpty()) {
        format.tail = QByteArray::fromHex(kDefaultTail);
        ui->dataTailEdit->setText("CC DD");
    }
    m_parser.setFormat(format);
}

void Widget::setFrameSettingsEnabled(bool enabled)
{
    ui->DataFrameMode->setEnabled(enabled);
    ui->dataCount->setEnabled(enabled);
    ui->dataTailEdit->setEnabled(enabled);
    ui->dataHeadEdit->setEnabled(enabled);
}

void Widget::openSerial()
{
    applySerialSettings();
    applyFrameFormat();

    // 每次打开都是新一轮，重新给一次乱码提示的机会
    m_frameDropReported = false;

    if (m_serial->open(QIODevice::ReadWrite)) {
        setFrameSettingsEnabled(false);     // 采集期间不允许修改帧格式
        ui->TextRxEdit->appendPlainText("[串口打开]");
    } else {
        QMessageBox::critical(this, "提示", "串口打开失败");
    }
}

void Widget::closeSerial()
{
    m_serial->close();
    setFrameSettingsEnabled(true);
    ui->TextRxEdit->appendPlainText("[串口关闭]");
}

/*==============================================================================
 * 接收
 *============================================================================*/
void Widget::onSerialReadyRead()
{
    if (!m_serial->isOpen()) {
        return;
    }
    const QByteArray chunk = m_serial->readAll();
    if (m_frameMode) {
        handleFrames(chunk);
    } else {
        handlePlainData(chunk);
    }
}

void Widget::handlePlainData(const QByteArray &chunk)
{
    const ByteCodec::TextFormat format =
        ByteCodec::textFormatFromText(ui->RxformCb->currentText());
    m_rxPending += ByteCodec::decodeBytes(chunk, format);

    // 内容过长时立即输出，避免长时间不刷新
    if (m_rxPending.size() > kRxFlushMaxChars) {
        flushRxText();
        return;
    }
    // 每次收到数据就重置超时，把同一批数据合并成一行
    m_rxFlushTimer.start();
}

void Widget::handleFrames(const QByteArray &chunk)
{
    int droppedBytes = 0;
    const QList<QByteArray> frames = m_parser.feed(chunk, &droppedBytes);

    // 收到好帧就复位"乱码提示"，下一轮乱码才会再提示一次
    if (!frames.isEmpty()) {
        m_frameDropReported = false;
    } else if (droppedBytes > 0 && !m_frameDropReported) {
        m_frameDropReported = true;
        reportFrameDrop();
    }

    for (const QByteArray &frame : frames) {
        ui->TextRxEdit->appendPlainText(QString(kRxPrefix) + ByteCodec::formatHex(frame));
        updateChartFromFrame(frame);
    }
}

// 数据帧模式下收到数据却拼不出完整帧时，把线索打到接收区（每轮乱码只提示一次）
void Widget::reportFrameDrop()
{
    const FrameFormat &format = m_parser.format();
    ui->TextRxEdit->appendPlainText(
        "[未识别]" + ByteCodec::formatHex(m_parser.lastDroppedBytes())
        + "  未匹配数据帧，期望帧长 " + QString::number(format.frameLength())
        + "，长度字节 " + QString::number(format.dataLength)
        + "，包头 " + ByteCodec::formatHex(format.head)
        + "，包尾 " + ByteCodec::formatHex(format.tail));
}

void Widget::flushRxText()
{
    m_rxFlushTimer.stop();
    if (m_rxPending.isEmpty()) {
        return;
    }
    ui->TextRxEdit->appendPlainText(QString(kRxPrefix) + m_rxPending);
    m_rxPending.clear();
}

/*==============================================================================
 * 发送
 *============================================================================*/
bool Widget::sendText(bool timed)
{
    if (!m_serial->isOpen()) {
        return false;
    }
    if (!m_serial->isWritable()) {
        ui->TextRxEdit->appendPlainText("[发送失败]");
        return false;
    }
    // 背压：写缓冲堆积说明发送速度快过串口实际吞吐，本次直接跳过，
    // 否则缓冲会越积越多，表现为延迟持续增大
    if (m_serial->bytesToWrite() > kTxMaxPendingBytes) {
        return false;
    }

    const QString text = ui->TextTxEdit->toPlainText();
    if (text.isEmpty()) {
        ui->TextRxEdit->appendPlainText("[发送内容不能为空]");
        return false;
    }

    const ByteCodec::TextFormat format =
        ByteCodec::textFormatFromText(ui->TxformCb->currentText());
    const QByteArray payload = ByteCodec::encodeText(text, format);

    m_serial->write(payload);

    const QString echo = ByteCodec::decodeBytes(payload, format);
    if (timed) {
        // 高速定时发送：先累计，由 m_txEchoTimer 按周期汇总输出，
        // 避免每秒上千次 appendPlainText 把界面拖死
        ++m_txEchoCount;
        m_txEchoLastText = echo;
    } else {
        ui->TextRxEdit->appendPlainText(QString(kTxPrefix) + echo);
    }
    return true;
}

// 定时发送间隔（毫秒）：下限在 kTxMinIntervalMs 处兜底，
// 即使界面配置被改坏也不会掉进性能急剧退化的区间
int Widget::txIntervalMs() const
{
    return qMax(kTxMinIntervalMs, ui->IntervalTimeCount->value());
}

// 把本周期内累计的定时发送次数汇总成一行输出
void Widget::flushTxEcho()
{
    if (m_txEchoCount <= 0) {
        return;
    }
    if (m_txEchoCount == 1) {
        // 低频时与原行为完全一致：一次发送一行
        ui->TextRxEdit->appendPlainText(QString(kTimedTxPrefix) + m_txEchoLastText);
    } else {
        ui->TextRxEdit->appendPlainText(QString(kTimedTxPrefix) + " 共 "
                                        + QString::number(m_txEchoCount) + " 次  最近 "
                                        + m_txEchoLastText);
    }
    m_txEchoCount = 0;
    m_txEchoLastText.clear();
}

void Widget::onTxTimeout()
{
    if (!m_timedSend) {
        return;
    }

    const qint64 interval = txIntervalMs();

    // 绝对时隙自校正：以"应当发出的时间点"为准，把已经到期的时隙补齐。
    // 系统定时器唤醒偏晚时靠补发把平均间隔拉回目标值，
    // 这样 1ms 这种小于系统时钟精度的间隔也能达到目标速率。
    int burst = 0;
    while (m_txNextDueMs <= m_txClock.elapsed() && burst < kTxMaxBurstPerTick) {
        if (ui->TextTxEdit->toPlainText().isEmpty()) {
            ui->TimeSendMode->setCheckState(Qt::Unchecked);  // 没有内容就不空转
            return;
        }
        if (!sendText(true)) {
            break;                          // 背压：本轮先不再补，等下次唤醒
        }
        m_txNextDueMs += interval;
        ++burst;
    }

    // 唤醒过晚导致欠账太多时不再无限追赶，直接跳到当前时间之后
    const qint64 now = m_txClock.elapsed();
    if (m_txNextDueMs <= now) {
        m_txNextDueMs = now + interval;
    }
    m_txTimer.start(static_cast<int>(qMax<qint64>(1, m_txNextDueMs - now)));
}

void Widget::on_TextSendRxBt_clicked()
{
    if (m_timedSend) {
        return;                             // 定时发送期间忽略手动点击
    }
    sendText(false);
}

void Widget::on_TimeSendMode_checkStateChanged(const Qt::CheckState &arg1)
{
    m_timedSend = (arg1 == Qt::Checked);
    ui->IntervalTimeCount->setEnabled(!m_timedSend);

    if (m_timedSend) {
        m_txEchoCount = 0;
        m_txEchoLastText.clear();
        m_txEchoTimer.start();
        // 以启动时刻为基准排定时隙，第一个时隙在一个间隔之后
        m_txClock.start();
        m_txNextDueMs = txIntervalMs();
        m_txTimer.start(static_cast<int>(m_txNextDueMs));
    } else {
        m_txTimer.stop();
        flushTxEcho();                      // 停止时把剩余的汇总打出来
        m_txEchoTimer.stop();
    }
}

/*==============================================================================
 * 图表
 *============================================================================*/
void Widget::refreshChart()
{
    m_chart.refreshView();
}

void Widget::updateChartFromFrame(const QByteArray &frame)
{
    if (!m_chartMode) {
        return;
    }

    const ByteCodec::ValueType type =
        ByteCodec::valueTypeFromText(ui->dataTypeCb->currentText());
    const double value = ByteCodec::readValue(frame, m_parser.format().dataOffset(), type);

    ui->ChartRxEdit->appendPlainText(ByteCodec::formatHex(frame)
                                     + "  有效数据  " + QString::number(value));
    m_chart.appendPoint(value);
}

void Widget::updateCursor(QMouseEvent *event)
{
    if (!m_chart.isInitialized()) {
        return;
    }

    // 1.# 鼠标位置换算成图表坐标
    const QPointF value = m_chart.mapToValue(event->pos());
    m_cursorPos.setX(value.x());

    // 2.# 取曲线在 x 处的插值作为 y（取不到时保留上一次的 y）
    if (const std::optional<double> y = m_chart.yValueAt(m_cursorPos.x())) {
        m_cursorPos.setY(*y);
    }

    // 3.# 刷新十字游标与坐标显示
    m_chart.moveCursor(m_cursorPos.x(), m_cursorPos.y());
    ui->ChartRealTimXYEdit->setText(pointText(m_cursorPos));
}

void Widget::sampleCursor()
{
    if (m_sampleStep == 0) {
        // 第一次采样
        m_sampleStep = 1;
        m_firstSample = m_cursorPos;
        ui->ChartXYEdit->appendPlainText("【第一次采样】");
        ui->ChartXYEdit->appendPlainText(pointText(m_cursorPos));
    } else {
        // 第二次采样：输出两点差值
        m_sampleStep = 0;
        ui->ChartXYEdit->appendPlainText("【第二次采样】");
        ui->ChartXYEdit->appendPlainText(pointText(m_cursorPos));
        ui->ChartXYEdit->appendPlainText("【改变值】");
        ui->ChartXYEdit->appendPlainText("ChangeX:"
            + QString::number(m_cursorPos.x() - m_firstSample.x(), 'f', 2));
        ui->ChartXYEdit->appendPlainText("ChangeY:"
            + QString::number(m_cursorPos.y() - m_firstSample.y(), 'f', 2));
        ui->ChartXYEdit->appendPlainText(" ");
    }
}

void Widget::on_XrangeCount_valueChanged(int arg1)
{
    m_chart.setWindowSize(arg1);
}

void Widget::on_YmaxCount_valueChanged(double arg1)
{
    if (arg1 - ui->YminCount->value() < kMinAxisSpan) {
        ui->YmaxCount->setValue(ui->YminCount->value() + kAxisSpanPadding);
        return;
    }
    m_chart.setYRange(ui->YminCount->value(), arg1);
}

void Widget::on_YminCount_valueChanged(double arg1)
{
    if (ui->YmaxCount->value() - arg1 < kMinAxisSpan) {
        ui->YminCount->setValue(ui->YmaxCount->value() - kAxisSpanPadding);
        return;
    }
    m_chart.setYRange(arg1, ui->YmaxCount->value());
}

/*==============================================================================
 * 模式切换
 *============================================================================*/
void Widget::on_DataFrameMode_checkStateChanged(const Qt::CheckState &arg1)
{
    if (arg1 == Qt::Checked) {
        m_frameMode = true;
        ui->RxformCb->setCurrentText("HEX");    // 数据帧一律按 HEX 显示
        ui->RxformCb->setEnabled(false);
    } else {
        ui->ChartMode->setCheckState(Qt::Unchecked);   // 绘图依赖数据帧
        m_frameMode = false;
        ui->RxformCb->setEnabled(true);
    }
}

void Widget::on_ChartMode_checkStateChanged(const Qt::CheckState &arg1)
{
    if (arg1 == Qt::Checked) {
        m_chartMode = true;
        // 串口未打开时自动勾上数据帧模式；串口已打开则必须已勾选数据帧
        if (!m_serial->isOpen()) {
            ui->DataFrameMode->setCheckState(Qt::Checked);
        }
        if (!ui->DataFrameMode->isChecked()) {
            ui->ChartMode->setCheckState(Qt::Unchecked);
        }
    } else {
        m_chartMode = false;
    }
}

/*==============================================================================
 * 界面清理
 *============================================================================*/
void Widget::clearAllText()
{
    ui->TextRxEdit->clear();
    ui->TextTxEdit->clear();
    ui->ChartRxEdit->clear();
    ui->ChartXYEdit->clear();
}

void Widget::resetAllState()
{
    m_serial->close();
    setFrameSettingsEnabled(true);          // 关闭串口后帧格式重新可编辑

    clearAllText();
    m_chart.clear();

    // 关闭所有模式（信号会同步把对应的标志位清零）
    ui->ChartMode->setCheckState(Qt::Unchecked);
    ui->DataFrameMode->setCheckState(Qt::Unchecked);
    ui->TimeSendMode->setCheckState(Qt::Unchecked);

    // 清空内部缓冲与计时
    m_rxFlushTimer.stop();
    m_txTimer.stop();
    m_txEchoTimer.stop();
    m_rxPending.clear();
    m_parser.clear();

    m_txEchoCount = 0;
    m_txEchoLastText.clear();
    m_timedSend = false;
    m_frameMode = false;
    m_chartMode = false;
    m_sampleStep = 0;
    m_frameDropReported = false;

    scanSerialPorts();
}

void Widget::on_clearAllBt_clicked()
{
    clearAllText();
    m_chart.clear();
}

void Widget::on_clearAllBt_1_clicked()
{
    clearAllText();
    m_chart.clear();
}

void Widget::on_ClearTextTxBt_clicked()
{
    ui->TextRxEdit->clear();
}

void Widget::on_ClearTextRxBt_clicked()
{
    ui->TextTxEdit->clear();
}

void Widget::on_ClearChartBt_clicked()
{
    m_chart.clear();
}

void Widget::on_ClearChartRxBt_clicked()
{
    ui->ChartRxEdit->clear();
}

void Widget::on_ClearChartChangeBt_clicked()
{
    ui->ChartXYEdit->clear();
}

void Widget::on_openBt_clicked()
{
    openSerial();
}

void Widget::on_openBt_1_clicked()
{
    openSerial();
}

void Widget::on_closeBt_clicked()
{
    closeSerial();
}

void Widget::on_closeBt_1_clicked()
{
    closeSerial();
}

void Widget::on_refreshBt_clicked()
{
    resetAllState();
}

void Widget::on_refreshBt_1_clicked()
{
    resetAllState();
}
