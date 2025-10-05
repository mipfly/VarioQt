#include "MagnetometerCompensation.h"
#include <QVector>
#include <Eigen/Dense>
#include <unsupported/Eigen/NonLinearOptimization>
#include <unsupported/Eigen/NumericalDiff>
#include <iostream>
#include <vector>
#include <algorithm>
#include <cmath>
#include "magneto.h"


MagnetometerCompensation::MagnetometerCompensation(QObject *parent) : QObject(parent)
{
}

void MagnetometerCompensation::onNewSensorData(const SensorData &data)
{
    if (magnetometerSamples.size() < maxSamples) {
        magnetometerSamples.append(Eigen::Vector3f(data.magnetometer.x, data.magnetometer.y, data.magnetometer.z));
        if (magnetometerSamples.size() == maxSamples) {
            calculateCompensation();
        }
    }
}

void MagnetometerCompensation::test()
{
    magnetometerSamples.append(Eigen::Vector3f(-5595,-430,-759));
    magnetometerSamples.append(Eigen::Vector3f(-5722,-353,-741));
    magnetometerSamples.append(Eigen::Vector3f(-5679,-398,-779));
    magnetometerSamples.append(Eigen::Vector3f(-5712,-396,-773));
    magnetometerSamples.append(Eigen::Vector3f(-5763,-299,-721));
    magnetometerSamples.append(Eigen::Vector3f(-5767,-399,-812));
    magnetometerSamples.append(Eigen::Vector3f(-5750,-367,-792));
    magnetometerSamples.append(Eigen::Vector3f(-5754,-405,-789));
    magnetometerSamples.append(Eigen::Vector3f(-5758,-423,-825));
    magnetometerSamples.append(Eigen::Vector3f(-5788,-340,-780));
    magnetometerSamples.append(Eigen::Vector3f(-5779,-252,-755));
    magnetometerSamples.append(Eigen::Vector3f(-5740,-373,-811));
    magnetometerSamples.append(Eigen::Vector3f(-5728,-380,-856));
    magnetometerSamples.append(Eigen::Vector3f(-5681,-504,-839));
    magnetometerSamples.append(Eigen::Vector3f(-5642,-556,-687));
    magnetometerSamples.append(Eigen::Vector3f(-5586,-650,-712));
    magnetometerSamples.append(Eigen::Vector3f(-5529,-801,-591));
    magnetometerSamples.append(Eigen::Vector3f(-5459,-899,-452));
    magnetometerSamples.append(Eigen::Vector3f(-5345,-936,-313));
    magnetometerSamples.append(Eigen::Vector3f(-5353,-827,-191));
    magnetometerSamples.append(Eigen::Vector3f(-5207,-969,-11));
    magnetometerSamples.append(Eigen::Vector3f(-5160,-845,310));
    magnetometerSamples.append(Eigen::Vector3f(-5052,-936,416));
    magnetometerSamples.append(Eigen::Vector3f(-4926,-842,615));
    magnetometerSamples.append(Eigen::Vector3f(-4959,-554,764));
    magnetometerSamples.append(Eigen::Vector3f(-4982,-400,822));
    magnetometerSamples.append(Eigen::Vector3f(-4976,-323,907));
    magnetometerSamples.append(Eigen::Vector3f(-4958,9,984));
    magnetometerSamples.append(Eigen::Vector3f(-4938,5,969));
    magnetometerSamples.append(Eigen::Vector3f(-5007,94,957));
    magnetometerSamples.append(Eigen::Vector3f(-5015,338,1005));
    magnetometerSamples.append(Eigen::Vector3f(-5092,498,951));
    magnetometerSamples.append(Eigen::Vector3f(-5219,857,1035));
    magnetometerSamples.append(Eigen::Vector3f(-5101,753,930));
    magnetometerSamples.append(Eigen::Vector3f(-5227,1069,841));
    magnetometerSamples.append(Eigen::Vector3f(-5186,1108,729));
    magnetometerSamples.append(Eigen::Vector3f(-5214,1271,547));
    magnetometerSamples.append(Eigen::Vector3f(-5381,1543,494));
    magnetometerSamples.append(Eigen::Vector3f(-5330,1478,285));
    magnetometerSamples.append(Eigen::Vector3f(-5430,1631,150));
    magnetometerSamples.append(Eigen::Vector3f(-5470,1646,-56));
    magnetometerSamples.append(Eigen::Vector3f(-5573,1696,-346));
    magnetometerSamples.append(Eigen::Vector3f(-5631,1733,-511));
    magnetometerSamples.append(Eigen::Vector3f(-5707,1720,-700));
    magnetometerSamples.append(Eigen::Vector3f(-5752,1436,-910));
    magnetometerSamples.append(Eigen::Vector3f(-5743,1422,-1089));
    magnetometerSamples.append(Eigen::Vector3f(-5717,1270,-1311));
    magnetometerSamples.append(Eigen::Vector3f(-5864,1161,-1337));
    magnetometerSamples.append(Eigen::Vector3f(-5828,784,-1379));
    magnetometerSamples.append(Eigen::Vector3f(-5846,640,-1440));
    magnetometerSamples.append(Eigen::Vector3f(-5832,448,-1594));
    magnetometerSamples.append(Eigen::Vector3f(-5824,223,-1564));
    magnetometerSamples.append(Eigen::Vector3f(-5814,160,-1538));
    magnetometerSamples.append(Eigen::Vector3f(-5731,-121,-1530));
    magnetometerSamples.append(Eigen::Vector3f(-5730,-172,-1453));
    magnetometerSamples.append(Eigen::Vector3f(-5737,-341,-1451));
    magnetometerSamples.append(Eigen::Vector3f(-5720,-413,-1322));
    magnetometerSamples.append(Eigen::Vector3f(-5768,-365,-1056));
    magnetometerSamples.append(Eigen::Vector3f(-5621,-692,-1099));
    magnetometerSamples.append(Eigen::Vector3f(-5541,-850,-1202));
    magnetometerSamples.append(Eigen::Vector3f(-5560,-832,-1007));
    magnetometerSamples.append(Eigen::Vector3f(-5511,-941,-814));
    magnetometerSamples.append(Eigen::Vector3f(-5523,-753,-605));
    magnetometerSamples.append(Eigen::Vector3f(-5540,-640,-317));
    magnetometerSamples.append(Eigen::Vector3f(-5655,-158,-142));
    magnetometerSamples.append(Eigen::Vector3f(-5693,634,69));
    magnetometerSamples.append(Eigen::Vector3f(-5588,1426,179));
    magnetometerSamples.append(Eigen::Vector3f(-5234,1817,353));
    magnetometerSamples.append(Eigen::Vector3f(-4756,2162,463));
    magnetometerSamples.append(Eigen::Vector3f(-4282,2299,632));
    magnetometerSamples.append(Eigen::Vector3f(-3993,2386,724));
    magnetometerSamples.append(Eigen::Vector3f(-3628,2622,614));
    magnetometerSamples.append(Eigen::Vector3f(-3315,2855,582));
    magnetometerSamples.append(Eigen::Vector3f(-3125,2770,436));
    magnetometerSamples.append(Eigen::Vector3f(-2933,2804,448));
    magnetometerSamples.append(Eigen::Vector3f(-2745,2751,434));
    magnetometerSamples.append(Eigen::Vector3f(-2563,2683,417));
    magnetometerSamples.append(Eigen::Vector3f(-2279,2785,343));
    magnetometerSamples.append(Eigen::Vector3f(-1898,2688,19));
    magnetometerSamples.append(Eigen::Vector3f(-1811,2782,-179));
    magnetometerSamples.append(Eigen::Vector3f(-1757,2734,-402));
    magnetometerSamples.append(Eigen::Vector3f(-1637,2793,-634));
    magnetometerSamples.append(Eigen::Vector3f(-1573,2725,-868));
    magnetometerSamples.append(Eigen::Vector3f(-1615,2720,-1122));
    magnetometerSamples.append(Eigen::Vector3f(-1657,2775,-1333));
    magnetometerSamples.append(Eigen::Vector3f(-1806,2832,-1481));
    magnetometerSamples.append(Eigen::Vector3f(-1895,2850,-1606));
    magnetometerSamples.append(Eigen::Vector3f(-1941,2830,-1794));
    magnetometerSamples.append(Eigen::Vector3f(-2135,2971,-1866));
    magnetometerSamples.append(Eigen::Vector3f(-2330,2979,-2020));
    magnetometerSamples.append(Eigen::Vector3f(-2522,2935,-2091));
    magnetometerSamples.append(Eigen::Vector3f(-2645,2903,-2227));
    magnetometerSamples.append(Eigen::Vector3f(-2783,2885,-2237));
    magnetometerSamples.append(Eigen::Vector3f(-2921,3005,-2267));
    magnetometerSamples.append(Eigen::Vector3f(-3138,2904,-2285));
    magnetometerSamples.append(Eigen::Vector3f(-3491,3057,-2254));
    magnetometerSamples.append(Eigen::Vector3f(-3625,3014,-2116));
    magnetometerSamples.append(Eigen::Vector3f(-3818,2937,-2004));
    magnetometerSamples.append(Eigen::Vector3f(-4041,2927,-1874));
    magnetometerSamples.append(Eigen::Vector3f(-4270,3003,-1680));
    magnetometerSamples.append(Eigen::Vector3f(-4313,2952,-1551));
    magnetometerSamples.append(Eigen::Vector3f(-4522,2936,-1330));
    magnetometerSamples.append(Eigen::Vector3f(-4457,3072,-1224));
    magnetometerSamples.append(Eigen::Vector3f(-4499,2995,-805));
    magnetometerSamples.append(Eigen::Vector3f(-4536,2753,-322));
    magnetometerSamples.append(Eigen::Vector3f(-4563,2668,-72));
    magnetometerSamples.append(Eigen::Vector3f(-4542,2271,507));
    magnetometerSamples.append(Eigen::Vector3f(-4543,1742,954));
    magnetometerSamples.append(Eigen::Vector3f(-4362,1338,1251));
    magnetometerSamples.append(Eigen::Vector3f(-4077,1151,1564));
    magnetometerSamples.append(Eigen::Vector3f(-3923,778,1621));
    magnetometerSamples.append(Eigen::Vector3f(-3794,377,1721));
    magnetometerSamples.append(Eigen::Vector3f(-3371,-174,1768));
    magnetometerSamples.append(Eigen::Vector3f(-2989,-454,1688));
    magnetometerSamples.append(Eigen::Vector3f(-2818,-634,1617));
    magnetometerSamples.append(Eigen::Vector3f(-2567,-704,1634));
    magnetometerSamples.append(Eigen::Vector3f(-2340,-637,1625));
    magnetometerSamples.append(Eigen::Vector3f(-2113,-584,1528));
    magnetometerSamples.append(Eigen::Vector3f(-1979,-612,1498));
    magnetometerSamples.append(Eigen::Vector3f(-1992,-573,1617));
    magnetometerSamples.append(Eigen::Vector3f(-1725,-545,1515));
    magnetometerSamples.append(Eigen::Vector3f(-1516,-181,1431));
    magnetometerSamples.append(Eigen::Vector3f(-1408,134,1450));
    magnetometerSamples.append(Eigen::Vector3f(-1371,116,1358));
    magnetometerSamples.append(Eigen::Vector3f(-1335,153,1351));
    magnetometerSamples.append(Eigen::Vector3f(-1328,396,1375));
    magnetometerSamples.append(Eigen::Vector3f(-1368,500,1330));
    magnetometerSamples.append(Eigen::Vector3f(-1264,550,1261));
    magnetometerSamples.append(Eigen::Vector3f(-1393,765,1271));
    magnetometerSamples.append(Eigen::Vector3f(-1493,880,1256));
    magnetometerSamples.append(Eigen::Vector3f(-1640,1147,1256));
    magnetometerSamples.append(Eigen::Vector3f(-1787,1178,1262));
    magnetometerSamples.append(Eigen::Vector3f(-2094,1207,1425));
    magnetometerSamples.append(Eigen::Vector3f(-2403,1375,1586));
    magnetometerSamples.append(Eigen::Vector3f(-2492,1572,1411));
    magnetometerSamples.append(Eigen::Vector3f(-2617,1561,1389));
    magnetometerSamples.append(Eigen::Vector3f(-2887,1689,1452));
    magnetometerSamples.append(Eigen::Vector3f(-3107,1654,1348));
    magnetometerSamples.append(Eigen::Vector3f(-3387,1807,1367));
    magnetometerSamples.append(Eigen::Vector3f(-3569,1620,1368));
    magnetometerSamples.append(Eigen::Vector3f(-3777,1594,1410));
    magnetometerSamples.append(Eigen::Vector3f(-3915,1476,1465));
    magnetometerSamples.append(Eigen::Vector3f(-4060,1218,1406));
    magnetometerSamples.append(Eigen::Vector3f(-4157,1302,1443));
    magnetometerSamples.append(Eigen::Vector3f(-4253,1309,1406));
    magnetometerSamples.append(Eigen::Vector3f(-4346,1160,1421));
    magnetometerSamples.append(Eigen::Vector3f(-4438,961,1361));
    magnetometerSamples.append(Eigen::Vector3f(-4434,765,1328));
    magnetometerSamples.append(Eigen::Vector3f(-4632,859,1298));
    magnetometerSamples.append(Eigen::Vector3f(-4761,764,1167));
    magnetometerSamples.append(Eigen::Vector3f(-4912,877,1134));
    magnetometerSamples.append(Eigen::Vector3f(-4887,823,1168));
    magnetometerSamples.append(Eigen::Vector3f(-4670,896,1299));
    magnetometerSamples.append(Eigen::Vector3f(-4431,799,1409));
    magnetometerSamples.append(Eigen::Vector3f(-4363,727,1395));
    magnetometerSamples.append(Eigen::Vector3f(-4261,922,1550));
    magnetometerSamples.append(Eigen::Vector3f(-4080,749,1593));
    magnetometerSamples.append(Eigen::Vector3f(-3884,864,1649));
    magnetometerSamples.append(Eigen::Vector3f(-3639,1225,1707));
    magnetometerSamples.append(Eigen::Vector3f(-3361,1253,1672));
    magnetometerSamples.append(Eigen::Vector3f(-3308,1238,1622));
    magnetometerSamples.append(Eigen::Vector3f(-3154,1417,1567));
    magnetometerSamples.append(Eigen::Vector3f(-2992,1516,1494));
    magnetometerSamples.append(Eigen::Vector3f(-2808,1777,1437));
    magnetometerSamples.append(Eigen::Vector3f(-2839,1764,1408));
    magnetometerSamples.append(Eigen::Vector3f(-2985,1922,1293));
    magnetometerSamples.append(Eigen::Vector3f(-3111,2054,1101));
    magnetometerSamples.append(Eigen::Vector3f(-3595,2293,1102));
    magnetometerSamples.append(Eigen::Vector3f(-4298,2104,967));
    magnetometerSamples.append(Eigen::Vector3f(-4815,1858,800));
    magnetometerSamples.append(Eigen::Vector3f(-5288,1517,553));
    magnetometerSamples.append(Eigen::Vector3f(-5527,1051,335));
    magnetometerSamples.append(Eigen::Vector3f(-5702,711,219));
    magnetometerSamples.append(Eigen::Vector3f(-5734,566,198));
    magnetometerSamples.append(Eigen::Vector3f(-5669,193,25));
    magnetometerSamples.append(Eigen::Vector3f(-5669,-61,-88));
    magnetometerSamples.append(Eigen::Vector3f(-5639,-338,-188));
    magnetometerSamples.append(Eigen::Vector3f(-5590,-575,-400));
    magnetometerSamples.append(Eigen::Vector3f(-5550,-700,-697));
    magnetometerSamples.append(Eigen::Vector3f(-5466,-908,-800));
    magnetometerSamples.append(Eigen::Vector3f(-5293,-1256,-1003));
    magnetometerSamples.append(Eigen::Vector3f(-5012,-1509,-1317));
    magnetometerSamples.append(Eigen::Vector3f(-4702,-1866,-1373));
    magnetometerSamples.append(Eigen::Vector3f(-4576,-1884,-1299));
    magnetometerSamples.append(Eigen::Vector3f(-4340,-2187,-1332));
    magnetometerSamples.append(Eigen::Vector3f(-4178,-2290,-1241));
    magnetometerSamples.append(Eigen::Vector3f(-3912,-2376,-1361));
    magnetometerSamples.append(Eigen::Vector3f(-3760,-2493,-1291));
    magnetometerSamples.append(Eigen::Vector3f(-3644,-2547,-1127));
    magnetometerSamples.append(Eigen::Vector3f(-3454,-2502,-964));
    magnetometerSamples.append(Eigen::Vector3f(-3233,-2579,-840));
    magnetometerSamples.append(Eigen::Vector3f(-2958,-2839,-812));
    magnetometerSamples.append(Eigen::Vector3f(-2839,-2694,-657));
    magnetometerSamples.append(Eigen::Vector3f(-2803,-2669,-535));
    magnetometerSamples.append(Eigen::Vector3f(-2806,-2665,-412));
    magnetometerSamples.append(Eigen::Vector3f(-2872,-2596,-168));
    magnetometerSamples.append(Eigen::Vector3f(-2870,-2561,11));
    magnetometerSamples.append(Eigen::Vector3f(-3071,-2421,158));
    magnetometerSamples.append(Eigen::Vector3f(-3143,-2381,258));
    magnetometerSamples.append(Eigen::Vector3f(-3234,-2215,470));
    magnetometerSamples.append(Eigen::Vector3f(-3395,-2079,564));
    magnetometerSamples.append(Eigen::Vector3f(-3535,-2063,559));
    magnetometerSamples.append(Eigen::Vector3f(-3802,-1857,669));
    magnetometerSamples.append(Eigen::Vector3f(-4106,-1781,476));
    magnetometerSamples.append(Eigen::Vector3f(-4679,-1581,237));
    magnetometerSamples.append(Eigen::Vector3f(-5097,-1327,-271));
    magnetometerSamples.append(Eigen::Vector3f(-5407,-1035,-836));
    magnetometerSamples.append(Eigen::Vector3f(-5540,-602,-1491));
    magnetometerSamples.append(Eigen::Vector3f(-5460,-330,-2202));
    magnetometerSamples.append(Eigen::Vector3f(-5383,-268,-2284));
    magnetometerSamples.append(Eigen::Vector3f(-5257,-291,-2562));
    magnetometerSamples.append(Eigen::Vector3f(-5060,-369,-2872));
    magnetometerSamples.append(Eigen::Vector3f(-5050,-245,-2883));
    magnetometerSamples.append(Eigen::Vector3f(-4795,-357,-3092));
    magnetometerSamples.append(Eigen::Vector3f(-4659,-340,-3233));
    magnetometerSamples.append(Eigen::Vector3f(-4380,-366,-3459));
    magnetometerSamples.append(Eigen::Vector3f(-4175,-410,-3575));
    magnetometerSamples.append(Eigen::Vector3f(-3872,-432,-3773));
    magnetometerSamples.append(Eigen::Vector3f(-3655,-419,-3804));
    magnetometerSamples.append(Eigen::Vector3f(-3439,-478,-3882));
    magnetometerSamples.append(Eigen::Vector3f(-3282,-486,-3894));
    magnetometerSamples.append(Eigen::Vector3f(-3257,-533,-3951));
    magnetometerSamples.append(Eigen::Vector3f(-3423,-346,-3944));
    magnetometerSamples.append(Eigen::Vector3f(-3443,-57,-3914));
    magnetometerSamples.append(Eigen::Vector3f(-3453,88,-3931));
    magnetometerSamples.append(Eigen::Vector3f(-3747,353,-3778));
    magnetometerSamples.append(Eigen::Vector3f(-3952,666,-3708));
    magnetometerSamples.append(Eigen::Vector3f(-4192,1033,-3446));
    magnetometerSamples.append(Eigen::Vector3f(-4770,1607,-2741));
    magnetometerSamples.append(Eigen::Vector3f(-5248,2099,-1327));
    magnetometerSamples.append(Eigen::Vector3f(-5102,1860,378));
    magnetometerSamples.append(Eigen::Vector3f(-4780,1362,976));
    magnetometerSamples.append(Eigen::Vector3f(-4448,693,1360));
    magnetometerSamples.append(Eigen::Vector3f(-4167,-82,1431));
    magnetometerSamples.append(Eigen::Vector3f(-3912,-106,1552));
    magnetometerSamples.append(Eigen::Vector3f(-3657,-442,1585));
    magnetometerSamples.append(Eigen::Vector3f(-3650,-830,1436));
    magnetometerSamples.append(Eigen::Vector3f(-3452,-1076,1409));
    magnetometerSamples.append(Eigen::Vector3f(-3304,-1256,1259));
    magnetometerSamples.append(Eigen::Vector3f(-3097,-1348,1333));
    magnetometerSamples.append(Eigen::Vector3f(-2865,-1382,1279));
    magnetometerSamples.append(Eigen::Vector3f(-2631,-1290,1319));
    magnetometerSamples.append(Eigen::Vector3f(-2372,-1135,1362));
    magnetometerSamples.append(Eigen::Vector3f(-2124,-1023,1398));
    magnetometerSamples.append(Eigen::Vector3f(-1953,-1163,1351));
    magnetometerSamples.append(Eigen::Vector3f(-1985,-1122,1377));
    magnetometerSamples.append(Eigen::Vector3f(-1797,-1156,1322));
    magnetometerSamples.append(Eigen::Vector3f(-1664,-921,1334));
    magnetometerSamples.append(Eigen::Vector3f(-1510,-648,1359));
    magnetometerSamples.append(Eigen::Vector3f(-1406,-423,1358));
    magnetometerSamples.append(Eigen::Vector3f(-1352,-160,1370));
    magnetometerSamples.append(Eigen::Vector3f(-1299,76,1384));
    magnetometerSamples.append(Eigen::Vector3f(-1379,-21,1466));
    magnetometerSamples.append(Eigen::Vector3f(-1568,128,1477));
    magnetometerSamples.append(Eigen::Vector3f(-1561,448,1471));
    magnetometerSamples.append(Eigen::Vector3f(-1641,559,1471));
    magnetometerSamples.append(Eigen::Vector3f(-1814,822,1500));
    magnetometerSamples.append(Eigen::Vector3f(-2013,873,1550));
    magnetometerSamples.append(Eigen::Vector3f(-2395,1000,1580));
    magnetometerSamples.append(Eigen::Vector3f(-2846,1234,1583));
    magnetometerSamples.append(Eigen::Vector3f(-3419,1763,1309));
    magnetometerSamples.append(Eigen::Vector3f(-4328,2325,445));
    magnetometerSamples.append(Eigen::Vector3f(-4857,2574,-1371));
    magnetometerSamples.append(Eigen::Vector3f(-4164,2170,-2960));
    magnetometerSamples.append(Eigen::Vector3f(-2755,1254,-3921));
    magnetometerSamples.append(Eigen::Vector3f(-1735,541,-4025));
    magnetometerSamples.append(Eigen::Vector3f(-1125,39,-3905));
    magnetometerSamples.append(Eigen::Vector3f(-1312,-207,-4023));
    magnetometerSamples.append(Eigen::Vector3f(-1515,-290,-4003));
    magnetometerSamples.append(Eigen::Vector3f(-1331,-653,-4016));
    magnetometerSamples.append(Eigen::Vector3f(-1563,-688,-3946));
    magnetometerSamples.append(Eigen::Vector3f(-1970,-800,-4036));
    magnetometerSamples.append(Eigen::Vector3f(-2077,-954,-4060));
    magnetometerSamples.append(Eigen::Vector3f(-1963,-1151,-3994));
    magnetometerSamples.append(Eigen::Vector3f(-2235,-1185,-4018));
    magnetometerSamples.append(Eigen::Vector3f(-2476,-1160,-4005));
    magnetometerSamples.append(Eigen::Vector3f(-2750,-1072,-3980));
    magnetometerSamples.append(Eigen::Vector3f(-2842,-1069,-4016));
    magnetometerSamples.append(Eigen::Vector3f(-3206,-901,-3923));
    magnetometerSamples.append(Eigen::Vector3f(-3439,-759,-3909));
    magnetometerSamples.append(Eigen::Vector3f(-3512,-635,-3966));
    magnetometerSamples.append(Eigen::Vector3f(-3742,-372,-3903));
    magnetometerSamples.append(Eigen::Vector3f(-4051,361,-3807));
    magnetometerSamples.append(Eigen::Vector3f(-4544,1514,-3137));
    magnetometerSamples.append(Eigen::Vector3f(-4793,2523,-1710));
    magnetometerSamples.append(Eigen::Vector3f(-4466,2803,-486));
    magnetometerSamples.append(Eigen::Vector3f(-4186,2743,16));
    magnetometerSamples.append(Eigen::Vector3f(-4075,2786,230));
    magnetometerSamples.append(Eigen::Vector3f(-3903,2727,246));
    magnetometerSamples.append(Eigen::Vector3f(-3614,2747,258));
    magnetometerSamples.append(Eigen::Vector3f(-3417,2873,297));
    magnetometerSamples.append(Eigen::Vector3f(-3029,2670,313));
    magnetometerSamples.append(Eigen::Vector3f(-2708,2589,333));
    magnetometerSamples.append(Eigen::Vector3f(-2474,2624,316));
    magnetometerSamples.append(Eigen::Vector3f(-2303,2588,266));
    magnetometerSamples.append(Eigen::Vector3f(-1975,2520,200));
    magnetometerSamples.append(Eigen::Vector3f(-1926,2793,-136));
    magnetometerSamples.append(Eigen::Vector3f(-2017,2793,-136));
    magnetometerSamples.append(Eigen::Vector3f(-1846,2687,-342));
    magnetometerSamples.append(Eigen::Vector3f(-1509,2633,-686));
    magnetometerSamples.append(Eigen::Vector3f(-1509,2633,-686));
    magnetometerSamples.append(Eigen::Vector3f(-1592,2793,-870));
    magnetometerSamples.append(Eigen::Vector3f(-1519,2686,-1291));
    magnetometerSamples.append(Eigen::Vector3f(-1519,2686,-1291));
    magnetometerSamples.append(Eigen::Vector3f(-1433,2651,-1435));
    magnetometerSamples.append(Eigen::Vector3f(-1753,2760,-1769));
    magnetometerSamples.append(Eigen::Vector3f(-1753,2760,-1769));
    magnetometerSamples.append(Eigen::Vector3f(-1938,2808,-1949));
    magnetometerSamples.append(Eigen::Vector3f(-2285,2854,-2064));
    magnetometerSamples.append(Eigen::Vector3f(-2285,2854,-2064));
    magnetometerSamples.append(Eigen::Vector3f(-2300,2818,-2231));
    magnetometerSamples.append(Eigen::Vector3f(-2486,2818,-2250));
    magnetometerSamples.append(Eigen::Vector3f(-2486,2818,-2250));
    magnetometerSamples.append(Eigen::Vector3f(-2699,2994,-2223));
    magnetometerSamples.append(Eigen::Vector3f(-3221,2914,-2259));
    magnetometerSamples.append(Eigen::Vector3f(-3221,2914,-2259));
    magnetometerSamples.append(Eigen::Vector3f(-3706,2951,-2248));
    magnetometerSamples.append(Eigen::Vector3f(-4707,2508,-2173));
    magnetometerSamples.append(Eigen::Vector3f(-4707,2508,-2173));
    magnetometerSamples.append(Eigen::Vector3f(-5367,1890,-1993));
    magnetometerSamples.append(Eigen::Vector3f(-5763,-283,-1261));
    magnetometerSamples.append(Eigen::Vector3f(-5763,-283,-1261));
    magnetometerSamples.append(Eigen::Vector3f(-5183,-1355,-1250));
    magnetometerSamples.append(Eigen::Vector3f(-3058,-2769,-1455));
    magnetometerSamples.append(Eigen::Vector3f(-2487,-2970,-1565));
    magnetometerSamples.append(Eigen::Vector3f(-2487,-2970,-1565));
    magnetometerSamples.append(Eigen::Vector3f(-1442,-2948,-1672));
    magnetometerSamples.append(Eigen::Vector3f(-1211,-2802,-1337));
    magnetometerSamples.append(Eigen::Vector3f(-1211,-2802,-1337));
    magnetometerSamples.append(Eigen::Vector3f(-1103,-2822,-937));
    magnetometerSamples.append(Eigen::Vector3f(-1209,-2770,-684));
    magnetometerSamples.append(Eigen::Vector3f(-1209,-2770,-684));
    magnetometerSamples.append(Eigen::Vector3f(-1531,-2587,-267));
    magnetometerSamples.append(Eigen::Vector3f(-1693,-2704,-144));
    magnetometerSamples.append(Eigen::Vector3f(-1693,-2704,-144));
    magnetometerSamples.append(Eigen::Vector3f(-2125,-2643,38));
    magnetometerSamples.append(Eigen::Vector3f(-2294,-2641,98));
    magnetometerSamples.append(Eigen::Vector3f(-2294,-2641,98));
    magnetometerSamples.append(Eigen::Vector3f(-2671,-2664,63));
    magnetometerSamples.append(Eigen::Vector3f(-2857,-2685,-103));
    magnetometerSamples.append(Eigen::Vector3f(-2857,-2685,-103));
    magnetometerSamples.append(Eigen::Vector3f(-3130,-2653,-284));
    magnetometerSamples.append(Eigen::Vector3f(-3354,-2527,-309));
    magnetometerSamples.append(Eigen::Vector3f(-3354,-2527,-309));
    magnetometerSamples.append(Eigen::Vector3f(-3538,-2602,-582));
    magnetometerSamples.append(Eigen::Vector3f(-3677,-2437,-583));
    magnetometerSamples.append(Eigen::Vector3f(-3677,-2437,-583));
    magnetometerSamples.append(Eigen::Vector3f(-3740,-2508,-853));
    magnetometerSamples.append(Eigen::Vector3f(-3818,-2574,-1059));
    magnetometerSamples.append(Eigen::Vector3f(-3818,-2251,-919));
    magnetometerSamples.append(Eigen::Vector3f(-4861,-1720,-1132));
    magnetometerSamples.append(Eigen::Vector3f(-5431,-1051,-1114));
    magnetometerSamples.append(Eigen::Vector3f(-5632,-343,-1430));
    magnetometerSamples.append(Eigen::Vector3f(-5718,226,-1714));
    magnetometerSamples.append(Eigen::Vector3f(-5696,327,-1873));
    magnetometerSamples.append(Eigen::Vector3f(-5730,419,-1810));
    magnetometerSamples.append(Eigen::Vector3f(-5683,370,-2099));
    magnetometerSamples.append(Eigen::Vector3f(-5531,255,-2354));
    magnetometerSamples.append(Eigen::Vector3f(-5630,262,-2212));
    magnetometerSamples.append(Eigen::Vector3f(-5665,72,-2016));
    magnetometerSamples.append(Eigen::Vector3f(-5684,41,-1979));
    magnetometerSamples.append(Eigen::Vector3f(-5601,-303,-1997));
    magnetometerSamples.append(Eigen::Vector3f(-5595,-461,-1889));
    magnetometerSamples.append(Eigen::Vector3f(-5631,-525,-1715));
    magnetometerSamples.append(Eigen::Vector3f(-5566,-697,-1684));
    magnetometerSamples.append(Eigen::Vector3f(-5561,-747,-1550));
    magnetometerSamples.append(Eigen::Vector3f(-5562,-870,-1467));
    magnetometerSamples.append(Eigen::Vector3f(-5578,-906,-1205));
    magnetometerSamples.append(Eigen::Vector3f(-5614,-837,-1018));
    magnetometerSamples.append(Eigen::Vector3f(-5510,-992,-859));
    magnetometerSamples.append(Eigen::Vector3f(-5489,-991,-614));
    magnetometerSamples.append(Eigen::Vector3f(-5441,-1012,-455));
    magnetometerSamples.append(Eigen::Vector3f(-5415,-918,-375));
    magnetometerSamples.append(Eigen::Vector3f(-5446,-778,-197));
    magnetometerSamples.append(Eigen::Vector3f(-5402,-679,54));
    magnetometerSamples.append(Eigen::Vector3f(-5355,-499,226));
    magnetometerSamples.append(Eigen::Vector3f(-5333,-455,360));
    magnetometerSamples.append(Eigen::Vector3f(-5369,-213,533));
    magnetometerSamples.append(Eigen::Vector3f(-5412,-121,485));
    magnetometerSamples.append(Eigen::Vector3f(-5529,223,621));
    magnetometerSamples.append(Eigen::Vector3f(-5481,374,544));
    magnetometerSamples.append(Eigen::Vector3f(-5537,558,506));
    magnetometerSamples.append(Eigen::Vector3f(-5481,624,543));
    magnetometerSamples.append(Eigen::Vector3f(-5449,879,681));
    magnetometerSamples.append(Eigen::Vector3f(-5495,1047,493));
    magnetometerSamples.append(Eigen::Vector3f(-5558,1233,440));
    magnetometerSamples.append(Eigen::Vector3f(-5658,1455,299));
    magnetometerSamples.append(Eigen::Vector3f(-5640,1404,172));
    magnetometerSamples.append(Eigen::Vector3f(-5633,1443,-16));
    magnetometerSamples.append(Eigen::Vector3f(-5684,1546,-191));
    magnetometerSamples.append(Eigen::Vector3f(-5654,1665,-285));
    magnetometerSamples.append(Eigen::Vector3f(-5658,1623,-440));
    magnetometerSamples.append(Eigen::Vector3f(-5654,1754,-542));
    magnetometerSamples.append(Eigen::Vector3f(-5500,1934,-634));
    magnetometerSamples.append(Eigen::Vector3f(-5351,2220,-827));
    magnetometerSamples.append(Eigen::Vector3f(-4857,2441,-1087));
    magnetometerSamples.append(Eigen::Vector3f(-4319,2724,-1436));
    magnetometerSamples.append(Eigen::Vector3f(-3361,2915,-1386));
    magnetometerSamples.append(Eigen::Vector3f(-2885,2924,-1504));
    magnetometerSamples.append(Eigen::Vector3f(-2696,2947,-1688));
    magnetometerSamples.append(Eigen::Vector3f(-2659,2820,-1898));
    magnetometerSamples.append(Eigen::Vector3f(-2643,2919,-1852));
    magnetometerSamples.append(Eigen::Vector3f(-2230,2669,-2068));
    magnetometerSamples.append(Eigen::Vector3f(-2204,2708,-1925));
    magnetometerSamples.append(Eigen::Vector3f(-2643,2783,-1876));
    magnetometerSamples.append(Eigen::Vector3f(-2920,2949,-1782));
    magnetometerSamples.append(Eigen::Vector3f(-3111,2895,-1997));
    magnetometerSamples.append(Eigen::Vector3f(-3549,2954,-1778));
    magnetometerSamples.append(Eigen::Vector3f(-3768,2883,-1836));
    magnetometerSamples.append(Eigen::Vector3f(-4098,3025,-1602));
    magnetometerSamples.append(Eigen::Vector3f(-4101,2818,-1454));
    magnetometerSamples.append(Eigen::Vector3f(-4239,2849,-1338));
    magnetometerSamples.append(Eigen::Vector3f(-4362,2976,-1018));
    magnetometerSamples.append(Eigen::Vector3f(-4190,2782,-867));
    magnetometerSamples.append(Eigen::Vector3f(-4221,2855,-502));
    magnetometerSamples.append(Eigen::Vector3f(-4264,2763,-342));
    magnetometerSamples.append(Eigen::Vector3f(-4196,2677,-148));
    magnetometerSamples.append(Eigen::Vector3f(-4129,2748,5));
    magnetometerSamples.append(Eigen::Vector3f(-4151,2665,129));
    magnetometerSamples.append(Eigen::Vector3f(-3875,2681,232));
    magnetometerSamples.append(Eigen::Vector3f(-3372,2629,290));
    magnetometerSamples.append(Eigen::Vector3f(-2781,2406,588));
    magnetometerSamples.append(Eigen::Vector3f(-2038,2138,614));
    magnetometerSamples.append(Eigen::Vector3f(-1363,1757,589));
    magnetometerSamples.append(Eigen::Vector3f(-856,1456,586));
    magnetometerSamples.append(Eigen::Vector3f(-543,1021,464));
    magnetometerSamples.append(Eigen::Vector3f(-250,466,405));
    magnetometerSamples.append(Eigen::Vector3f(-102,-155,280));
    magnetometerSamples.append(Eigen::Vector3f(-76,-444,269));
    magnetometerSamples.append(Eigen::Vector3f(-51,-633,85));
    magnetometerSamples.append(Eigen::Vector3f(48,-857,-22));
    magnetometerSamples.append(Eigen::Vector3f(85,-998,-177));
    magnetometerSamples.append(Eigen::Vector3f(110,-1202,-352));
    magnetometerSamples.append(Eigen::Vector3f(163,-1291,-599));
    magnetometerSamples.append(Eigen::Vector3f(185,-1363,-788));
    magnetometerSamples.append(Eigen::Vector3f(178,-1147,-782));
    magnetometerSamples.append(Eigen::Vector3f(283,-1369,-1094));
    magnetometerSamples.append(Eigen::Vector3f(357,-1325,-1320));
    magnetometerSamples.append(Eigen::Vector3f(364,-1354,-1463));
    magnetometerSamples.append(Eigen::Vector3f(336,-1217,-1609));
    magnetometerSamples.append(Eigen::Vector3f(374,-1119,-1746));
    magnetometerSamples.append(Eigen::Vector3f(368,-1069,-1954));
    magnetometerSamples.append(Eigen::Vector3f(363,-1003,-2074));
    magnetometerSamples.append(Eigen::Vector3f(354,-829,-2171));
    magnetometerSamples.append(Eigen::Vector3f(385,-681,-2257));
    magnetometerSamples.append(Eigen::Vector3f(321,-502,-2311));
    magnetometerSamples.append(Eigen::Vector3f(289,-189,-2340));
    magnetometerSamples.append(Eigen::Vector3f(273,-53,-2410));
    magnetometerSamples.append(Eigen::Vector3f(240,126,-2393));
    magnetometerSamples.append(Eigen::Vector3f(234,271,-2393));
    magnetometerSamples.append(Eigen::Vector3f(189,427,-2380));
    magnetometerSamples.append(Eigen::Vector3f(157,632,-2294));
    magnetometerSamples.append(Eigen::Vector3f(163,695,-2155));
    magnetometerSamples.append(Eigen::Vector3f(138,860,-2050));
    magnetometerSamples.append(Eigen::Vector3f(87,952,-1827));
    magnetometerSamples.append(Eigen::Vector3f(31,1120,-1609));
    magnetometerSamples.append(Eigen::Vector3f(31,1127,-1437));
    magnetometerSamples.append(Eigen::Vector3f(-106,1295,-1196));
    magnetometerSamples.append(Eigen::Vector3f(-61,1213,-1074));
    magnetometerSamples.append(Eigen::Vector3f(-88,1156,-822));
    magnetometerSamples.append(Eigen::Vector3f(-79,1112,-740));
    magnetometerSamples.append(Eigen::Vector3f(-98,1104,-629));
    magnetometerSamples.append(Eigen::Vector3f(-79,997,-479));
    magnetometerSamples.append(Eigen::Vector3f(-151,918,-316));
    magnetometerSamples.append(Eigen::Vector3f(-126,838,-149));
    magnetometerSamples.append(Eigen::Vector3f(-167,648,-13));
    magnetometerSamples.append(Eigen::Vector3f(-161,554,85));
    magnetometerSamples.append(Eigen::Vector3f(-159,428,198));
    magnetometerSamples.append(Eigen::Vector3f(-52,278,57));
    magnetometerSamples.append(Eigen::Vector3f(-217,209,175));
    magnetometerSamples.append(Eigen::Vector3f(39,-144,44));
    magnetometerSamples.append(Eigen::Vector3f(6,-197,55));
    magnetometerSamples.append(Eigen::Vector3f(84,-449,17));
    magnetometerSamples.append(Eigen::Vector3f(39,-708,-47));
    magnetometerSamples.append(Eigen::Vector3f(56,-737,-67));
    magnetometerSamples.append(Eigen::Vector3f(114,-636,-218));
    magnetometerSamples.append(Eigen::Vector3f(257,-639,-367));
    magnetometerSamples.append(Eigen::Vector3f(253,-474,-508));
    magnetometerSamples.append(Eigen::Vector3f(369,10,-787));
    magnetometerSamples.append(Eigen::Vector3f(201,756,-1080));
    magnetometerSamples.append(Eigen::Vector3f(-73,1324,-1464));
    magnetometerSamples.append(Eigen::Vector3f(-306,1561,-1896));
    magnetometerSamples.append(Eigen::Vector3f(-665,1939,-2134));
    magnetometerSamples.append(Eigen::Vector3f(-1231,2332,-2314));
    magnetometerSamples.append(Eigen::Vector3f(-1780,2527,-2457));
    magnetometerSamples.append(Eigen::Vector3f(-2274,2710,-2490));
    magnetometerSamples.append(Eigen::Vector3f(-2942,2798,-2367));
    magnetometerSamples.append(Eigen::Vector3f(-3683,2867,-2258));
    magnetometerSamples.append(Eigen::Vector3f(-4292,2718,-2069));
    magnetometerSamples.append(Eigen::Vector3f(-4764,2494,-1943));
    magnetometerSamples.append(Eigen::Vector3f(-5220,2074,-1983));
    magnetometerSamples.append(Eigen::Vector3f(-5571,1858,-1707));
    magnetometerSamples.append(Eigen::Vector3f(-5704,1343,-1720));
    magnetometerSamples.append(Eigen::Vector3f(-5799,813,-1694));
    magnetometerSamples.append(Eigen::Vector3f(-5795,437,-1751));
    magnetometerSamples.append(Eigen::Vector3f(-5748,173,-1859));
    magnetometerSamples.append(Eigen::Vector3f(-5745,-164,-1835));
    magnetometerSamples.append(Eigen::Vector3f(-5663,-330,-1819));
    magnetometerSamples.append(Eigen::Vector3f(-5601,-549,-1771));
    magnetometerSamples.append(Eigen::Vector3f(-5553,-777,-1555));
    //calculateCompensation();

    double x[1000],y[1000],z[1000];
    for(int i=0;i< magnetometerSamples.count();i++)
    {
        x[i] = magnetometerSamples.at(i).x();
        y[i] = magnetometerSamples.at(i).y();
        z[i] = magnetometerSamples.at(i).z();
    }
    processMagData(magnetometerSamples.count(),x,y,z);
}

// Define the struct for the functor
struct EllipsoidFunctor {
    using Scalar = float; // Define the Scalar type
    using InputType = Eigen::VectorXf;
    using ValueType = Eigen::VectorXf;
    using JacobianType = Eigen::MatrixXf;

    enum {
        InputsAtCompileTime = Eigen::Dynamic,
        ValuesAtCompileTime = Eigen::Dynamic
    };

    const Eigen::MatrixXf &data;
    EllipsoidFunctor(const Eigen::MatrixXf &d) : data(d) {}

    int operator()(const Eigen::VectorXf &params, Eigen::VectorXf &fvec) const {
        Eigen::Vector3f center = params.segment<3>(0);
        Eigen::Vector3f radii = params.segment<3>(3);
        Eigen::MatrixXf centered_data = data.colwise() - center;
        for (int i = 0; i < data.cols(); ++i) {
            fvec(i) = (centered_data.col(i).array() / radii.array()).square().sum() - 1;
        }
        return 0;
    }

    int inputs() const { return 6; } // Dimension of input space
    int values() const { return data.cols(); } // Dimension of value space
};

void MagnetometerCompensation::calculateCompensation() {
    // Convert QVector of Eigen::Vector3f to Eigen::MatrixXf
    int numSamples = magnetometerSamples.size();
    Eigen::MatrixXf data(3, numSamples);
    for (int i = 0; i < numSamples; ++i) {
        data.col(i) = magnetometerSamples[i];
    }

    // Initial guess for parameters (center and radii)
    Eigen::Vector3f mean = data.rowwise().mean();
    Eigen::MatrixXf centeredData = data.colwise() - mean;
    Eigen::MatrixXf cov = (centeredData * centeredData.transpose()) / float(numSamples - 1);
    Eigen::SelfAdjointEigenSolver<Eigen::MatrixXf> eigenSolver(cov);
    Eigen::Vector3f radii = eigenSolver.eigenvalues().cwiseSqrt() * sqrt(3);

    Eigen::VectorXf initialParams(6);
    initialParams << mean, radii;

    // Set up the functor and optimizer
    EllipsoidFunctor functor(data);
    Eigen::NumericalDiff<EllipsoidFunctor> numDiff(functor);
    Eigen::LevenbergMarquardt<Eigen::NumericalDiff<EllipsoidFunctor>, float> lm(numDiff);
    lm.parameters.maxfev = 2000;  // Max number of function evaluations
    Eigen::LevenbergMarquardtSpace::Status status = lm.minimize(initialParams);

    // Extract fitted parameters
    Eigen::Vector3f center = initialParams.segment<3>(0);
    Eigen::Vector3f fittedRadii = initialParams.segment<3>(3);

    // Calculate the soft iron correction matrix
    Eigen::Matrix3f softIronMatrix = Eigen::Matrix3f::Zero();
    for (int i = 0; i < 3; ++i) {
        softIronMatrix(i, i) = 1.0f / fittedRadii(i);
    }
    softIronMatrix = eigenSolver.eigenvectors() * softIronMatrix * eigenSolver.eigenvectors().transpose();

    // Normalize the soft iron matrix such that the (0,0) element becomes 1
    float normalizationFactor = softIronMatrix(0, 0);
    softIronMatrix /= normalizationFactor;

    // Emit the calculated compensation
    emit compensationCalculated(center, softIronMatrix);
}
