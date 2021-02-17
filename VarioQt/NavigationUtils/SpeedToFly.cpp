#include "SpeedToFly.h"
#include <math.h>

#include <QDebug>


/*
	Implementation based upon Reichmann, using a simplyfied model.
*/

SpeedToFly::SpeedToFly() {

}

/*
	setPolar , Speed in km/h and sink with - sign.

*/
void SpeedToFly::setPolar(	double minSinkSpeedKmh,
							double minSinkMs,
							double midSinkSpeedKmh,
							double midSinkMs,
							double highSinkSpeedKmh,
							double highSinkMs) {

    this->minSink_ = minSinkMs;
    this->minSinkSpeed_ = (minSinkSpeedKmh/3.6);
    this->midSink_ = midSinkMs;
    this->midSinkSpeed_ = (midSinkSpeedKmh/3.6);
    this->highSink_ = highSinkMs;
    this->highSinkSpeed_ = (highSinkSpeedKmh/3.6);

	/* Refresh parabola paramters */
	calcPolar();

}

SpeedToFly::~SpeedToFly() {
}

/*
	Calc parabola parameters
*/
void SpeedToFly::calcPolar() {

  double vHoriz1 = minSinkSpeed_;
  double vHoriz2 = midSinkSpeed_;
  double vHoriz3 = highSinkSpeed_;

  double vVerti1 = minSink_;
  double vVerti2 = midSink_;
  double vVerti3 = highSink_;

  double d = vHoriz1*vHoriz1*(vHoriz2-vHoriz3)+vHoriz2*vHoriz2*(vHoriz3-vHoriz1)+vHoriz3*vHoriz3*(vHoriz1-vHoriz2);

  if (d == 0.0) {
	_a = _aa = 0.0;
  } else {
	_a = _aa = ((vHoriz2-vHoriz3)*(vVerti1-vVerti3)+(vHoriz3-vHoriz1)*(vVerti2-vVerti3)) / d;
  }

  d = vHoriz2-vHoriz3;

  if (d == 0.0) {
	_b = _bb =0.0;
	} else {
      _b =_bb = (vVerti2-vVerti3-_aa*(vHoriz2*vHoriz2-vHoriz3*vHoriz3)) / d;
    }

  _c = _cc = vVerti3 - (_aa*vHoriz3*vHoriz3) - (_bb*vHoriz3);

}

/*

	Best GA with current sink and hw. If flying in rising air, give speed for min sink.

	headwindComponent in m/s
	currSink in m/s + for raising,  - sink.
	currAirSpd in m/s

*/
int SpeedToFly::getSpeedToFly(double headWindComponent, double currSink, double currAirSpd) {

	double minSpeed, polarSnk, dSink, dSpeed, gl, gl0, dd, bestd, bestSpd;

	bestd = 0.0;
	bestSpd = 0.0;
	double bestGl = 0.0;
	double bestVario = 0.0;
	double currPolarSink;
	double currAirSink;
	double resultingMinSink;

	/*If the wind is > min speed, no use to fly slower...*/
	if (headWindComponent > minSinkSpeed_) {
		minSpeed = headWindComponent + (1/3.6);
	} else {
		minSpeed = minSinkSpeed_;
	}

	resultingMinSink = getSinkAtSpeed(minSpeed);

	currPolarSink = getSinkAtSpeed(currAirSpd);
	currAirSink = currSink - (0-currPolarSink);

		//Total sink -1.000000 when sink@Airspeed 1.205652@40.000000 gives airmass 2.205652
		//Best GA@Kmh = 1.047597@57.500000
		//printf("Total sink %f when sink@Airspeed %f@%f gives airmass %f\n", currSink, currPolarSink, currAirSpd*3.6, currAirSink);

	/* You can stay in the air without going backwards,
	  fly at min sink...
	 */
	if (currAirSink > resultingMinSink) {
		for (double spd=minSpeed;spd<highSinkSpeed_;spd=spd+(0.5/3.6)) {
			polarSnk = getSinkAtSpeed(spd);
			dSink = (currAirSink-polarSnk);
			//printf("Speed = %f, polarSink = %f, dSink = %f, air= %f\n", spd*3.6, polarSnk, dSink, currAirSink);
			if ((dSink > 0.0) && (dSink > bestVario)) {
				bestVario = dSink;
				bestSpd = spd;
			}
		}
		bestGl = -99;
	} else {
		for (double spd=minSpeed;spd<highSinkSpeed_;spd=spd+(0.5/3.6)) {
			polarSnk = getSinkAtSpeed(spd);
			dSink = (polarSnk-currAirSink);
			dSpeed = spd - headWindComponent;
			gl = dSpeed/dSink;
			//printf("GA@Kmh = %f@%f Sink:%f\n", gl, (spd*3.6), dSink);
			/* If flying in raising air, fly as fast as possible.
				Change, because raising air handled above...
			*/
			if ((gl > bestGl)||((gl < 0.0)&&(gl < bestGl))) {
					bestGl = gl;
					bestSpd = spd;
			}
		}
	}


	qDebug() << "Best GA@Kmh = " << QString::number(bestGl) << " " << QString::number(bestSpd*3.6) << " HeadW:" << QString::number(headWindComponent)<< " Sink:" << QString::number(currSink) << " TAS:" << QString::number(currAirSpd);

	return (int)(bestSpd*3.6);
}

double SpeedToFly::getSinkAtSpeed(double spd) {
	return ( -(spd*spd*_a + spd*_b + _c) );
}

void SpeedToFly::getPolarMinMax(double &minSnk, double &maxGl) {

	double spd;
	double wnd;
	double snk;
	double gl;

	minSnk = 3.0;
	maxGl = 0.0;

	for (spd=minSinkSpeed_; spd<highSinkSpeed_; spd=spd+(0.5/3.6)) {
        snk = getSinkAtSpeed(spd);
        if (snk < minSnk) minSnk = snk;
        gl = spd/snk;
        if (gl > maxGl) maxGl = gl;
	}
}


/*
	Could be used to draw polar at screen in future implementation...
*/
void SpeedToFly::getPolar() {

	double spd;
	double wnd;

	for (spd=minSinkSpeed_; spd<highSinkSpeed_; spd=spd+(1.0/3.6)) {
		//printf("%d->%f at GA:%f\n", (int)(spd*3.6),getSinkAtSpeed(spd),  spd/getSinkAtSpeed(spd));
//		printf("%d;%f\n", (int)(spd*3.6),getSinkAtSpeed(spd));
	}


	//Test code...
	//for (wnd=0; wnd<10; wnd++) {
		//printf("%f->Speed(%d)\n", wnd, getSpeedToFly(wnd, -1));
		//printf("speedToFly=%d\n", getSpeedToFly(1.0, -0.5, (40.0/3.6) ));

	//}

}
