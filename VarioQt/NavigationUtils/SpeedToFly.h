#ifndef SPEEDTOFLY_H
#define SPEEDTOFLY_H

class SpeedToFly {

private:

    double a;
    double b;
    double c;

    double minSink_;
    double minSinkSpeed_;
    double midSink_;
    double midSinkSpeed_;
    double highSink_;
    double highSinkSpeed_;


	  /** these are the parabola parameters used for approximation */
	 double _a, _aa, _b, _bb, _c, _cc;


    void calcPolar();

public:
	SpeedToFly();
	~SpeedToFly();
	double	getSinkAtSpeed(double spd);

	void	setPolar(   double minSinkSpeed,
                            double minSink,
                            double midSinkSpeed,
                            double midSink,
                            double highSinkSpeed,
                            double highSink);

	int getSpeedToFly(double headWindComponent, double currSink , double currAirSpd);
	void getPolarMinMax(double &minSnk, double &maxGl);

	void getPolar();

};

#endif // SPEEDTOFLY_H
