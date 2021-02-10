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

private:
    int mPathMarkerSize;
    int mApperance;
    int mPointDrawPostscale;
    int mPathLengthSeconds;
};

#endif // TERMALCENTERINGUISETTINGS_H
