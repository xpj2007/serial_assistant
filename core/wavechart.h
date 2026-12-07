#ifndef CORE_WAVECHART_H
#define CORE_WAVECHART_H

#include <QtCharts>
#include <QPoint>
#include <QPointF>
#include <QVector>

#include <optional>

class QChartView;

/*==============================================================================
 * WaveChart —— 实时波形视图
 *
 * 把图表的全部 QtCharts 对象（QChart / 坐标轴 / 折线 / 游标）收进一个类里，
 * 界面层只需要"喂数据 + 定时刷新 + 查询坐标"，不再直接操作图表对象。
 *
 * 数据点上限 kMaxPoints，超出后按先进先出丢弃最旧的点。
 *============================================================================*/
class WaveChart
{
public:
    static constexpr int kMaxPoints = 10000;        // 数据点缓存上限

    WaveChart() = default;

    void init(QChartView *view);                    // 创建图表并挂到 QChartView 上
    bool isInitialized() const { return m_chart != nullptr; }

    /*------------------------------ 数据 ------------------------------*/
    void appendPoint(double value);                 // 追加一个采样值
    void clear();                                   // 清空全部数据点
    int  pointCount() const { return m_points.size(); }

    /*------------------------------ 视图 ------------------------------*/
    void refreshView();                             // 有新数据时才重绘
    void setWindowSize(int points);                 // X 轴可见点数
    void setYRange(double min, double max);         // Y 轴范围

    /*------------------------------ 坐标 ------------------------------*/
    QPointF mapToValue(const QPoint &viewPos) const;        // 像素 → 图表坐标
    std::optional<double> yValueAt(double x) const;         // 曲线上 x 处的插值
    void moveCursor(double x, double y);                    // 刷新十字游标

    double xMin() const;
    double xMax() const;
    double yMin() const;
    double yMax() const;

private:
    void updateXRange();

    QChart      *m_chart   = nullptr;
    QValueAxis  *m_axisX   = nullptr;
    QValueAxis  *m_axisY   = nullptr;
    QLineSeries *m_series  = nullptr;               // 数据折线
    QLineSeries *m_cursorV = nullptr;               // 竖向游标（跟随鼠标 X）
    QLineSeries *m_cursorH = nullptr;               // 横向游标（跟随鼠标 Y）

    QVector<QPointF> m_points;
    quint32 m_nextX      = 0;                       // 下一个点的 X 坐标
    int     m_windowSize = 100;                     // X 轴可见点数
    bool    m_dirty      = false;                   // 是否有待重绘的新数据
};

#endif // CORE_WAVECHART_H
