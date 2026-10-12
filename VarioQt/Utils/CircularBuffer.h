#ifndef CIRCULARBUFFER_H
#define CIRCULARBUFFER_H

#include <QList>

class CircularBuffer
{
public:
    CircularBuffer();
    void pushValue(int value);
    void setSize(int newSize);
    void reset();
    float average();
    bool dataGood();

private:
    QList<int> mValues;
    int mSize;
    int mPos;
    int mTotal;
    bool mDataGood;
};

#endif // CIRCULARBUFFER_H
