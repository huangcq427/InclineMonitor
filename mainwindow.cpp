#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QMessageBox>
#include <QDateTime>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , dataCount(0)
    , isSaving(false)
    , fileStream(nullptr)
{
    ui->setupUi(this);
    this->setWindowTitle("InclineMonitor 倾角监测上位机");

    // 串口初始化
    serialPort = new QSerialPort(this);
    connect(serialPort, &QSerialPort::readyRead, this, &MainWindow::readSerialData);

    // 扫描串口
    const auto ports = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &info : ports) {
        ui->comboPort->addItem(info.portName());
    }

    ui->comboBaud->addItems({"9600", "115200", "57600"});
    ui->comboBaud->setCurrentText("115200");

    // 图表初始化
    series = new QLineSeries();
    chart = new QChart();
    chart->addSeries(series);
    chart->setTitle("实时倾角数据曲线");

    axisX = new QValueAxis();
    axisX->setTitleText("数据点");
    axisX->setRange(0, 100);
    chart->addAxis(axisX, Qt::AlignBottom);
    series->attachAxis(axisX);

    axisY = new QValueAxis();
    axisY->setTitleText("倾角(°)");
    axisY->setRange(-90, 90);
    chart->addAxis(axisY, Qt::AlignLeft);
    series->attachAxis(axisY);
// 图表显示到界面
    QChartView *chartView = new QChartView(chart);
    chartView->setRenderHint(QPainter::Antialiasing);
    
    QVBoxLayout *layout = new QVBoxLayout(ui->layoutChart);
    layout->addWidget(chartView);

    // 按钮绑定
    connect(ui->btnOpen, &QPushButton::clicked, this, &MainWindow::openSerialPort);
    connect(ui->btnClose, &QPushButton::clicked, this, &MainWindow::closeSerialPort);
    connect(ui->btnClear, &QPushButton::clicked, this, &MainWindow::clearChart);
    connect(ui->btnSaveStart, &QPushButton::clicked, this, &MainWindow::startSaveData);
    connect(ui->btnSaveStop, &QPushButton::clicked, this, &MainWindow::stopSaveData);

    ui->btnClose->setEnabled(false);
}

MainWindow::~MainWindow()
{
    if (serialPort->isOpen())
        serialPort->close();
    if (dataFile.isOpen())
        dataFile.close();
    delete ui;
}

void MainWindow::openSerialPort()
{
    serialPort->setPortName(ui->comboPort->currentText());
    serialPort->setBaudRate(ui->comboBaud->currentText().toInt());
    serialPort->setDataBits(QSerialPort::Data8);
    serialPort->setParity(QSerialPort::NoParity);
    serialPort->setStopBits(QSerialPort::OneStop);
    serialPort->setFlowControl(QSerialPort::NoFlowControl);

    if (serialPort->open(QIODevice::ReadOnly)) {
        ui->labelStatus->setText("状态：串口已打开");
        ui->btnOpen->setEnabled(false);
        ui->btnClose->setEnabled(true);
    } else {
        QMessageBox::warning(this, "错误", "打开串口失败：" + serialPort->errorString());
    }
}

void MainWindow::closeSerialPort()
{
    if (serialPort->isOpen())
        serialPort->close();
    ui->labelStatus->setText("状态：串口已关闭");
    ui->btnOpen->setEnabled(true);
    ui->btnClose->setEnabled(false);
}

void MainWindow::readSerialData()
{
    QByteArray buf = serialPort->readAll();
    QString str = QString::fromUtf8(buf).trimmed();
    if (str.isEmpty()) return;

    bool ok;
    double angle = str.toDouble(&ok);
    if (!ok) return;

    ui->labelAngle->setText(QString::number(angle, 'f', 2) + " °");
    updateChart(angle);

    if (isSaving && fileStream) {
        QString time = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss.zzz");
        *fileStream << time << "," << angle << "\n";
        fileStream->flush();
    }
}

void MainWindow::updateChart(double angle)
{
    dataCount++;
    series->append(dataCount, angle);

    if (series->count() > 100) {
        series->removePoints(0, 1);
        axisX->setRange(dataCount - 99, dataCount);
    }
    chart->update();
}

void MainWindow::startSaveData()
{
    QString fname = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss") + "_倾角数据.csv";
    dataFile.setFileName(fname);

    if (dataFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        fileStream = new QTextStream(&dataFile);
        *fileStream << "时间,倾角(°)\n";
        isSaving = true;
        ui->labelSave->setText("保存中：" + fname);
    } else {
        QMessageBox::warning(this, "错误", "创建文件失败");
    }
}

void MainWindow::stopSaveData()
{
    if (dataFile.isOpen()) {
        dataFile.close();
        delete fileStream;
        fileStream = nullptr;
    }
    isSaving = false;
    ui->labelSave->setText("已停止保存");
}

void MainWindow::clearChart()
{
    series->clear();
    dataCount = 0;
    axisX->setRange(0, 100);
    ui->labelAngle->setText("0.00 °");
}