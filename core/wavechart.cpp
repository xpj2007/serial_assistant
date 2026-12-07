#include "wavechart.h"

#include <QChartView>

#include <algorithm>

/*============================初始化 ===================================*/
void WaveChart::init(QChartView *view)
{
    if (view == nullptr || m_chart != nullptr) {
        return;
    }

    // 1.# 数据折线
    m_series = new QLineSeries();
    m_series->setName("ADC波形显示");

    // 2.# 图表容器
    m_chart = new QChart();
    m_chart->addSeries(m_series);
    m_chart->setTitle("实时波形显示");
    m_chart->legend()->setVisible(true);
    m_chart->legend()->setAlignment(Qt::AlignBottom);

    // 3.# X 轴
    m_axisX = new QValueAxis();
    m_axisX->setTitleText("采样点");
    m_axisX->setRange(0, m_windowSize);
    m_chart->addAxis(m_axisX, Qt::AlignBottom);
    m_series->attachAxis(m_axisX);

    // 4.# Y 轴
    m_axisY = new QValueAxis();
    m_axisY->setTitleText("电压值");
    m_axisY->setRange(-100, 4300);
    m_chart->addAxis(m_axisY, Qt::AlignLeft);
    m_series->attachAxis(m_axisY);

    // 5.# 竖向游标（跟随鼠标 X）
    m_cursorV = new QLineSeries();
    m_cursorV->setPen(QPen(Qt::red, 0.5));
    m_chart->addSeries(m_cursorV);
    m_cursorV->attachAxis(m_axisY);
    m_cursorV->attachAxis(m_axisX);

    // 6.# 横向游标（跟随鼠标 Y）
    m_cursorH = new QLineSeries();
    m_cursorH->setPen(QPen(Qt::red, 0.5));
    m_chart->addSeries(m_cursorH);
    m_cursorH->attachAxis(m_axisY);
    m_cursorH->attachAxis(m_axisX);

    // 7.# 挂到界面上并开启抗锯齿
    view->setChart(m_chart);
    view->setRenderHint(QPainter::Antialiasing);
}

/*============================数据 =====================================*/
void WaveChart::appendPoint(double value)
{
    if (m_chart == nullptr) {
        return;
    }
    while (m_points.size() >= kMaxPoints) {
        m_points.removeFirst();                     // 缓存满，丢最旧的点
    }
    m_points.append(QPointF(static_cast<qreal>(m_nextX++), static_cast<qreal>(value)));
    m_dirty = true;
}

void WaveChart::clear()
{
    m_points.clear();
    m_nextX = 0;
    m_dirty = false;

    if (m_series != nullptr) {
        m_series->clear();
    }
    if (m_cursorV != nullptr) {
        m_cursorV->clear();
    }
    if (m_cursorH != nullptr) {
        m_cursorH->clear();
    }
}

/*============================视图 =====================================*/
void WaveChart::refreshView()
{
    if (m_chart == nullptr || m_series == nullptr || !m_dirty) {
        return;
    }
    m_dirty = false;
    m_series->replace(m_points);
    updateXRange();
}

void WaveChart::setWindowSize(int points)
{
    m_windowSize = std::max(1, points);
    updateXRange();
}

void WaveChart::setYRange(double min, double max)
{
    if (m_axisY == nullptr) {
        return;
    }
    m_axisY->setRange(min, max);
}

void WaveChart::updateXRange()
{
    if (m_axisX == nullptr) {
        return;
    }
    if (m_nextX > static_cast<quint32>(m_windowSize)) {
        // X 轴跟随最新点滚动
        m_axisX->setRange(static_cast<qreal>(m_nextX - static_cast<quint32>(m_windowSize)),
                          static_cast<qreal>(m_nextX));
    } else {
        // 数据不足一个窗口：整段显示（至少留 1 个单位的跨度，避免轴反向）
        const int lastIndex = std::max(1, static_cast<int>(m_points.size()) - 1);
        m_axisX->setRange(0, lastIndex);
    }
}

/*============================坐标 =====================================*/
QPointF WaveChart::mapToValue(const QPoint &viewPos) const
{
    if (m_chart == nullptr || m_series == nullptr) {
        return QPointF();
    }
    return m_chart->mapToValue(QPointF(viewPos), m_series);
}

std::optional<double> WaveChart::yValueAt(double x) const
{
    const qsizetype count = m_points.size();
    for (qsizetype i = 0; i + 1 < count; ++i) {
        const QPointF &p0 = m_points.at(i);
        const QPointF &p1 = m_points.at(i + 1);
        if (x >= p0.x() && x <= p1.x()) {
            const qreal dx = p1.x() - p0.x();
            if (dx <= 0.0) {
                return p0.y();
            }
            // 两点之间线性插值
            return p0.y() + (p1.y() - p0.y()) * (x - p0.x()) / dx;
        }
    }
    return std::nullopt;
}

void WaveChart::moveCursor(double x, double y)
{
    if (m_axisX == nullptr || m_axisY == nullptr || m_cursorV == nullptr || m_cursorH == nullptr) {
        return;
    }
    m_cursorV->clear();
    m_cursorV->append(x, m_axisY->max());
    m_cursorV->append(x, m_axisY->min());

    m_cursorH->clear();
    m_cursorH->append(m_axisX->min(), y);
    m_cursorH->append(m_axisX->max(), y);
}

/*============================轴范围查询 ================================*/
double WaveChart::xMin() const { return m_axisX != nullptr ? m_axisX->min() : 0.0; }
double WaveChart::xMax() const { return m_axisX != nullptr ? m_axisX->max() : 0.0; }
double WaveChart::yMin() const { return m_axisY != nullptr ? m_axisY->min() : 0.0; }
double WaveChart::yMax() const { return m_axisY != nullptr ? m_axisY->max() : 0.0; }
