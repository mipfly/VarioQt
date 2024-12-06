#ifndef MATRIX3X3_H
#define MATRIX3X3_H

#include <QVector3D>

class Matrix3x3
{
public:
    Matrix3x3() {
        for (int i = 0; i < 3; ++i) {
            for (int j = 0; j < 3; ++j) {
                data[i][j] = 0.0f;
            }
        }
    }

    float& operator()(int row, int col) {
        return data[row][col];
    }

    const float& operator()(int row, int col) const {
        return data[row][col];
    }

    QVector3D operator*(const QVector3D& vec) const {
        return QVector3D(
            data[0][0] * vec.x() + data[0][1] * vec.y() + data[0][2] * vec.z(),
            data[1][0] * vec.x() + data[1][1] * vec.y() + data[1][2] * vec.z(),
            data[2][0] * vec.x() + data[2][1] * vec.y() + data[2][2] * vec.z()
            );
    }

private:
    float data[3][3];
};

#endif // MATRIX3X3_H
