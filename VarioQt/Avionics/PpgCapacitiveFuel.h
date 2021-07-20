#ifndef PPGCAPACITIVEFUEL_H
#define PPGCAPACITIVEFUEL_H

#include <QDataStream>
#include <QList>

struct PpgCapacitiveMark
{
    int cDry;
    int cActl;
    int cWet;
};

class PpgCapacitiveFuel
{
public:
    PpgCapacitiveFuel();
    void addMark(PpgCapacitiveMark mark);
    void addMark();
    void removeLastMark();
    void removeAllMarks();
    int marksCount();
    PpgCapacitiveMark now() const;
    void setNow(const PpgCapacitiveMark &now);
    QString markTextAt(int index);

private:
    PpgCapacitiveMark mNow;
    QList<PpgCapacitiveMark> mMarks;
    void saveMarks();
    void loadMarks();
};

#endif // PPGCAPACITIVEFUEL_H
