#ifndef TERMALCENTERINGUISETTINGS_H
#define TERMALCENTERINGUISETTINGS_H


class TermalCenteringUiSettings
{
public:
    TermalCenteringUiSettings();

    int pathMarkerSize() const;
    void setPathMarkerSize(int pathMarkerSize);

    int apperance() const;
    void setApperance(int apperance);

    int pointDrawPostscale() const;
    void setPointDrawPostscale(int pointDrawPostscale);

    int pathLengthSeconds() const;
    void setPathLengthSeconds(int pathLengthSeconds);

    bool windCompensation() const;
    void setWindCompensation(bool windCompensation);

private:
    int mPathMarkerSize;
    int mApperance;
    int mPointDrawPostscale;
    int mPathLengthSeconds;
    bool mWindCompensation;
};

#endif // TERMALCENTERINGUISETTINGS_H
