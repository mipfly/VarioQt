#include "CircularBuffer.h"

#include <QList>

CircularBuffer::CircularBuffer()
{
    mPos = 0;
    mValues.clear();
    mDataGood = false;
    mTotal = 0;
}

void CircularBuffer::pushValue(int value)
{
    if(!mDataGood)
    {
        mValues.append(value);
        mTotal+=value;
        mPos++;
        if(mPos == mSize)
        {
            mDataGood = true;
            mPos = 0;
        }
    }
    else
    {
        mPos++;
        if(mPos == mSize)
            mPos=0;
        mTotal -= mValues.at(mPos);
        mTotal += value;
        mValues[mPos] = value;
    }
}

void CircularBuffer::setSize(int newSize)
{
    mValues.clear();
    mDataGood = false;
    mSize = newSize;
    mPos = 0;
    mTotal = 0;
}

float CircularBuffer::average()
{
    if(!mDataGood)
        return 0;
    else
    {
        return (float)mTotal / mSize;
    }
}

bool CircularBuffer::dataGood()
{
    return mDataGood;
}

void CircularBuffer::reset()
{
    mValues.clear(); mPos = 0; mTotal = 0; mDataGood = false;
}
