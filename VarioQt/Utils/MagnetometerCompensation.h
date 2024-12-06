#ifndef MAGNETOMETERCOMPENSATION_H
#define MAGNETOMETERCOMPENSATION_H

#include <QObject>
#include <QVector>
#include <Eigen/Dense>
#include "UnitsUtils/BaseUnit.h"

class MagnetometerCompensation : public QObject
{
    Q_OBJECT

public:
    explicit MagnetometerCompensation(QObject *parent = nullptr);

signals:
    void compensationCalculated(const Eigen::Vector3f &hardIronOffset, const Eigen::Matrix3f &softIronMatrix);

public slots:
    void onNewSensorData(const SensorData &data);
    void test();

private:
    QVector<Eigen::Vector3f> magnetometerSamples;
    const int maxSamples = 500;

    void calculateCompensation();
};

#endif // MAGNETOMETERCOMPENSATION_H
