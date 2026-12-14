#ifndef PLOTWINDOW_H
#define PLOTWINDOW_H

#include <QMainWindow>
#include <QStandardItem>
#include <QMutex>
#include <QList>
#include <memory>
#include <chrono>
#include <vector>
#include "plotwidget.h"

//#define USE_EMUL_DATA

class PlotConfig;

#ifdef USE_EMUL_DATA
#include "datasourceemul.h"
class DataSeriesEmul;
#endif

namespace Ui {
class PlotWindow;
}

enum class PlotType { RT_PLOT, IM_PLOT };

class PlotWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit PlotWindow(QWidget *parent = nullptr, PlotType type = PlotType::RT_PLOT);
    ~PlotWindow();

    // Export/Import 등 모달 다이얼로그를 띄우는 동안에는 nested event loop에 의해
    // 다른 PlotWindow의 refresh timer도 계속 timeout 되어 무거운 replot()이 발생할 수 있다.
    // 모달 다이얼로그를 여는 쪽에서 아래 함수로 열려있는 모든 PlotWindow의 refresh timer를
    // 잠시 멈췄다가 다시 시작한다.
    static void PauseAllRefreshTimers();
    static void ResumeAllRefreshTimers();

    PlotWidget *plot() const;
    QCPGraph *graph(int index) const;

public:
    int AddGraph(const QString &name, const QColor &color, const QString group_name = QString(""), int line_width = 1, int scatter_shape = 0, int scatter_skip = 0, bool visible = true);
    int GetGraphCount();
    void AddData(int gid, double key, double value);
    void SetGraphVisible(const QString &name, bool visible);
    void SelectGraph(const QString &name, int index = -1);
    void DeselectAllGraphs();
    void ResetPlot();   // clear data and remove all graphs
    void ResetData();   // clear data only
    void Replot();
    void SetWindowTitle(const QString& title);
    QString GetWindowTitle() const;
    // config x-Axis
    void AutoScroll(bool on);
    void AutoScrollWindow(double dt_sec);
    void SetXRange(double ti, double tf);
    void SetXBegin(double ti);
    void SetXEnd(double tf);
    // config y-Axis
    void AutoScale(bool on);
    void SetYRange(double lbound, double ubound);
    void SetYLBound(double lbound);
    void SetYUBound(double ubound);
    // config legend
    void ShowLegend(bool show);
    void SetLegendLocation(QFlags<Qt::AlignmentFlag> flag);
    // config style
    void SetLineWidth(int w);
    void SetLineStyle(int style);

    void DataUpdated(double recv_time);

    void RecalculatePlotLayout();
    PlotType GetType() { return _plotType; }

protected:
    void SetRefreshInterval(int ms);

    // drag & drop CSV file
    void dragEnterEvent(QDragEnterEvent* event);
    void dragLeaveEvent(QDragLeaveEvent* event);
    void dropEvent(QDropEvent* event);
    void dragMoveEvent(QDragEnterEvent* event);

protected:
    void ExtendAll();

protected:
    void hideEvent(QHideEvent* event);
    void closeEvent(QCloseEvent*);
    void keyPressEvent(QKeyEvent* event);
    void resizeEvent(QResizeEvent*);

signals:
    void widgetHidden(QWidget* widget);
    void widgetClosed(QWidget* widget);

private:
    void BuildConfig();
    QByteArray SavePlotConfig() const;
    bool RestorePlotConfig(const QByteArray &config);
    QByteArray SaveDataSeriesConfig() const;
    bool RestoreDataSeriesConfig(const QByteArray & config, const QString& name, QString& alias, QColor& color);
    QByteArray SavePlotOption() const;
    bool RestorePlotOption(const QByteArray &config);
    void UpdateLineStyle();

private slots:
    void OnConfigChanged(QStandardItem* item);
    void OnConfigItemGraphClicked(QString name, int index);
    void OnConfigItemGraphColorSelected(QString name, int index, QColor color);
    void OnConfigItemGraphRestoreNameActionSelected(QString name, int index);
    void OnConfigItemGraphShowDataInfoActionSelected(QString name, int index);
    void OnHorzScrollBarChanged(int value);
    void OnVertScrollBarChanged(int value);
    void OnXAxisRangeChanged(QCPRange range);
    void OnYAxisRangeChanged(QCPRange range);
    void OnSelectionChangedByUser();
    void OnClearTriggered();
    void OnResetTriggered();
    void OnImportTriggered();
    void OnAppendTriggered();
    void OnExportTriggered();
    void OnCloseTriggered();
    void OnExtendAllTriggered();
    void OnMousePressed(QMouseEvent*);
    void OnMouseReleased(QMouseEvent*);
    //void OnRangeChanged(const QCPRange &newRange, const QCPRange &oldRange);
    void OnRefreshRateFastTriggered();
    void OnRefreshRateNormalTriggered();
    void OnRefreshRateSlowTriggered();

private:
    Ui::PlotWindow *ui;
    PlotConfig* _plotConfig;
    QStandardItemModel* _configModel;
    PlotType _plotType;

    class ConfigOption
    {
    public:
        ConfigOption();
        bool x_axis_auto_scroll;
        double x_axis_auto_scroll_window;
        double x_axis_begin_sec;
        double x_axis_end_sec;
        bool y_axis_auto_scale;
        double y_axis_lbound;
        double y_axis_ubound;
        bool legend_visible;
        QFlags<Qt::AlignmentFlag> legend_location;
        unsigned int style_line_width;
        unsigned int style_line_style;
    };
    ConfigOption _configOption;

private:
    void AdjustPlotXRange();
    void AdjustPlotYRange();

    const QStandardItem* FindFirstConfigOptionItem(const QString& cat, const QString& item, int col = 0, bool recursive = false);
    const QStandardItem* FindFirstConfigOptionGroup(const QString& cat, const QString& group, int col = 0, bool recursive = false);

public slots:
    void OnRefreshPlot();

private:
    std::atomic<double> _lastRecvTime;
    std::atomic<bool> _isNewDataReceived;
    std::unique_ptr<QTimer> _refreshPlotTimer;
    int _refreshInterval_ms;

    static QList<PlotWindow *> _instances;

    // AddData()는 데이터 수신 스레드(네트워크/구독 콜백)에서 호출될 수 있으므로,
    // 그 자리에서 바로 QCPGraph(GUI 객체)를 건드리지 않고 pending buffer에만 쌓는다.
    // 실제 반영(QCPGraph::addData)은 GUI 스레드인 OnRefreshPlot()에서만 수행한다.
    struct PendingDataPoint
    {
        int gid;
        double key;
        double value;
    };
    std::vector<PendingDataPoint> _pendingData;
    QMutex _graphDataGuard; // _pendingData 보호용 (lock 보유 시간을 짧게 유지)

#ifdef USE_EMUL_DATA
public slots:
    void OnRecvEmul(const DataSeriesEmul& data);

private:
    std::unique_ptr<DataSourceEmul> _dataSource;
#endif
};

#endif // PLOTWINDOW_H
