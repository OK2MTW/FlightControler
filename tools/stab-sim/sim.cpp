// Letové scénáře v uzavřené smyčce: zjednodušený model letadla (vztlak s
// odtržením, tíha, motor, momenty) + SKUTEČNÝ kód firmware/attitude_filter
// a firmware/stabilizer. Hodnotí reakci stabilizátoru, ne přesnou letovou
// mechaniku konkrétního modelu.   Spuštění: tools\stab-sim\run.sh
#include "../../firmware/attitude_filter.h"
#include "../../firmware/stabilizer.h"
#include "../../firmware/flight_phase.h"
#include "../../firmware/ahrs.h"
#include "../../firmware/crsf.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <random>
#include <functional>

ServoTestCommand sharedServoTestGet() { return ServoTestCommand{}; }
void dshotEscRequestBeacon() {}
void settingsClampAll(Settings &) {}

static const double D2R = 0.017453292519943, R2D = 57.29577951308;
static double clampd(double v, double a, double b) { return v < a ? a : v > b ? b : v; }

struct Plane { // FRD tělo, NED svět
    double q[4] = {1,0,0,0}, v[3] = {13,0,0}, w[3] = {0,0,0}, h = 50; // v v ose těla
    double f[3] = {0,0,-1}; // měrná síla [g]
    void euler(double r, double p, double y) {
        double cr=cos(r/2),sr=sin(r/2),cp=cos(p/2),sp=sin(p/2),cy=cos(y/2),sy=sin(y/2);
        q[0]=cr*cp*cy+sr*sp*sy; q[1]=sr*cp*cy-cr*sp*sy; q[2]=cr*sp*cy+sr*cp*sy; q[3]=cr*cp*sy-sr*sp*cy; }
    double roll() const { return atan2(2*(q[0]*q[1]+q[2]*q[3]),1-2*(q[1]*q[1]+q[2]*q[2]))*R2D; }
    double pitch() const { return asin(clampd(2*(q[0]*q[2]-q[3]*q[1]),-1,1))*R2D; }
    void down(double d[3]) const { d[0]=2*(q[1]*q[3]-q[0]*q[2]); d[1]=2*(q[0]*q[1]+q[2]*q[3]); d[2]=q[0]*q[0]-q[1]*q[1]-q[2]*q[2]+q[3]*q[3]; }
    double speed() const { return sqrt(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]); }
    double alpha() const { return atan2(v[2], v[0]); }
    void step(double ail, double ele, double rud, double thr, double dt, bool held, double spinMom, double rollMom) {
        const double m=0.8,S=0.25,b=1.2,c=0.21,Ix=0.02,Iy=0.025,Iz=0.04;
        double V=speed()+1e-3, a=alpha(), be=asin(clampd(v[1]/V,-1,1)), qb=0.5*1.225*V*V;
        double as=14*D2R, CL;
        double lin=0.2+5*a;
        if (a>as) { double x=clampd((a-as)/(8*D2R),0,1); CL=(0.2+5*as)*(1-x)+x*0.9*sin(2*a); }
        else if (a<-as) { double x=clampd((-a-as)/(8*D2R),0,1); CL=(0.2-5*as)*(1-x)+x*0.9*sin(2*a); }
        else CL=lin;
        double sa=sin(a); double CD=0.04+0.06*CL*CL+(fabs(a)>as?1.2*sa*sa:0);
        double L=qb*S*CL, D=qb*S*CD, Y=-0.4*qb*S*be, T=6*thr*clampd(1-V/30,0,1);
        double F[3]={T-D*cos(a)+L*sin(a), Y, -D*sin(a)-L*cos(a)};
        double d[3]; down(d);
        bool st=fabs(a)>as;
        double eff=st?0.35:1; // odtržené křídlo: křidélka málo účinná
        double ph=w[0]*b/(2*V), qh=w[1]*c/(2*V), rh=w[2]*b/(2*V);
        ph=clampd(ph,-1,1); qh=clampd(qh,-1,1); rh=clampd(rh,-1,1);
        double Cl=0.12*eff*ail-(st?-0.10:0.45)*ph-0.05*be+0.10*rh;
        double Cm=-0.8*(a-1.1*D2R)+0.30*ele-12*qh;
        double Cn=0.08*be-0.12*rh+0.04*rud-(st?0.06*ail:0.004*ail);
        double M[3]={qb*S*b*Cl+rollMom, qb*S*c*Cm, qb*S*b*Cn+spinMom};
        double dw[3]={(M[0]-(Iz-Iy)*w[1]*w[2])/Ix,(M[1]-(Ix-Iz)*w[0]*w[2])/Iy,(M[2]-(Iy-Ix)*w[0]*w[1])/Iz};
        if (held) return;
        for(int i=0;i<3;i++) f[i]=F[i]/m/9.81;
        double dv[3]={F[0]/m+9.81*d[0]-(w[1]*v[2]-w[2]*v[1]),F[1]/m+9.81*d[1]-(w[2]*v[0]-w[0]*v[2]),F[2]/m+9.81*d[2]-(w[0]*v[1]-w[1]*v[0])};
        for(int i=0;i<3;i++){v[i]+=dv[i]*dt; w[i]+=dw[i]*dt;}
        rot(dt); h-=(v[0]*d[0]+v[1]*d[1]+v[2]*d[2])*dt;
    }
    void rot(double dt){ double h2=dt/2,a=q[0],b=q[1],c=q[2],d=q[3];
        q[0]+=h2*(-b*w[0]-c*w[1]-d*w[2]);q[1]+=h2*(a*w[0]+c*w[2]-d*w[1]);q[2]+=h2*(a*w[1]-b*w[2]+d*w[0]);q[3]+=h2*(a*w[2]+b*w[1]-c*w[0]);
        double n=sqrt(q[0]*q[0]+q[1]*q[1]+q[2]*q[2]+q[3]*q[3]);for(int i=0;i<4;i++)q[i]/=n; }
};
enum { OFF=0, HDG=1, LVL=2, RESC=3, NOLINK=4 };
struct In { double ail=0,ele=0,rud=0,thr=-100; int mode=LVL; bool armed=true; bool held=false; double spin=0; double rollMom=0; double hw[3]={0,0,0}; double ha[3]={0,0,0}; bool imu=true; };
static double g_sat=2000, g_acc=8, g_scale=1.015, g_gain=0.4; static bool g_truth=false;
typedef std::function<void(double,const Plane&,In&)> Sc;

static uint32_t base=1000;
static void run(const char*name, double T, double tick, const Plane &p0, Sc sc) {
    Ahrs flt; flightPhase.reset(); uint32_t lastImu=0; Plane p=p0; Settings s; std::mt19937 rng(1); std::normal_distribution<double> n(0,1);
    s.gainAileron=s.gainElevator=s.gainRudder=g_gain; s.cal.accelValid=s.cal.selfcheckValid=true; s.cal.neutralValidMask=15; s.altLimitEnabled=false;
    printf("\n### %s\n   t   rez |  naklon  sklon | odhad n.  odhad s. | V    vyska  alfa  n[g] | kridelka vyskovka smerovka plyn | hdgErr aw nejist.\n",name);
    double maxE=0,minH=1e9,maxN=0; int k=0; double out[4]={0,0,0,-100}; AhrsState st;
    base+=20000; double rel=0;
    { double d0[3]; p.down(d0); // odhad srovnaný v klidu ve výchozí poloze (8 s), aby chyba nevznikla startem simulace
      for(int i=0;i<4000;i++){ ImuSample ai; for(int j=0;j<3;j++){ai.gyroDps[j]=0.1+0.15*n(rng); ai.accelG[j]=d0[j]+0.02*n(rng);} ai.valid=true; flt.update(ai,0.002f,false,-100,base-8000+i*2);} }
    for(double t=0;t<T;t+=0.002,k++){
        In in; sc(t,p,in); uint32_t ms=base+(uint32_t)(t*1000+0.5);
        for(int j=0;j<2;j++){ if(in.held){ for(int i=0;i<3;i++)p.w[i]=in.hw[i]*D2R; p.rot(0.001); double d[3];p.down(d); for(int i=0;i<3;i++){p.f[i]=-d[i]+in.ha[i]; } p.v[0]=clampd(p.v[0]+in.ha[0]*9.81*0.001,0,40);p.v[1]=p.v[2]=0; }
            else p.step(out[0]/100,out[1]/100,out[2]/100,(out[3]+100)/200,0.001,false,in.spin,in.rollMom); }
        ImuSample ai; double vib=(out[3]>-95)?0.08:0;
        for(int i=0;i<3;i++){ ai.gyroDps[i]=clampd(p.w[i]*R2D*g_scale+0.1+0.15*n(rng),-g_sat,g_sat); ai.accelG[i]=clampd(-p.f[i]+0.02*n(rng)+vib*sin(t*230+i),-g_acc,g_acc);} // FW konvence: tíže +Z
        ai.valid=in.imu; flt.update(ai,0.002f,in.armed,in.thr,ms,!(k&1)); if(in.imu)lastImu=ms; bool imuOk=in.imu||ms-lastImu<100; st=flt.state();
        static uint16_t co[16]; if(k&1||k==0){ { FlightPhaseInputs fp; fp.armed=in.armed; fp.enginePct=(in.thr+100)/2; fp.baroOk=true; fp.altitudeM=p.h-p0.h+0.3*n(rng)*0; if(p0.h>5)fp.altitudeM=p.h; flightPhase.update(ms,fp,st); }
        if(g_truth){st.rollDeg=p.roll();st.pitchDeg=p.pitch();}
        uint16_t ch[16]; for(int i=0;i<16;i++)ch[i]=992;
        int m=in.mode; ch[s.map.throttle-1]=percentToCrsf((int16_t)in.thr); ch[s.map.aileronL-1]=ch[s.map.aileronR-1]=percentToCrsf((int16_t)in.ail);
        ch[s.map.elevator-1]=percentToCrsf((int16_t)in.ele); ch[s.map.rudder-1]=percentToCrsf((int16_t)in.rud);
        ch[s.map.chMode-1]=percentToCrsf(m==OFF?-100:m==LVL?100:0); ch[s.map.chEmergency-1]=percentToCrsf(m==RESC?100:-100);
        SystemState ss; uint8_t fm; stabilizerCompute(ms,0.004f,ch,co,s,st,m!=NOLINK,imuOk,in.armed,ss,fm); }
        double cmd[4]={(double)crsfToPercent(co[s.map.aileronL-1]),(double)crsfToPercent(co[s.map.elevator-1]),(double)crsfToPercent(co[s.map.rudder-1]),(double)crsfToPercent(co[s.map.throttle-1])};
        for(int i=0;i<4;i++) out[i]+=clampd(cmd[i]-out[i],-0.9,0.9); // servo ~0,22 s mezi krajními polohami
        double d[3],e[3];p.down(d); { double r=st.rollDeg*D2R,pt=st.pitchDeg*D2R; e[0]=-sin(pt);e[1]=sin(r)*cos(pt);e[2]=cos(r)*cos(pt);} double er=acos(clampd(d[0]*e[0]+d[1]*e[1]+d[2]*e[2],-1,1))*R2D;
        if(er>maxE)maxE=er; if(p.h<minH)minH=p.h; if(!in.held&&fabs(p.f[2])>maxN)maxN=fabs(p.f[2]);
        if(t>=rel){ rel+=tick; int m=in.mode; const char*mn[]={"VYP","SMER","VYR","ZACH","BEZSIG"}; printf("%5.1f %6s | %6.0f %6.0f | %6.0f %6.0f    | %4.1f %6.1f %5.0f %5.1f | %6.0f %8.0f %8.0f %5.0f | %5.0f %4.2f %3.0f\n",t,mn[m],p.roll(),p.pitch(),st.rollDeg,st.pitchDeg,p.speed(),p.h,p.alpha()*R2D,-p.f[2],out[0],out[1],out[2],out[3],stabDebug.hdgErrDeg,st.accelWeight,st.uncertaintyDeg); }
        if(p.h<0&&!in.held){double dd[3];p.down(dd);printf("%5.1f  ZEM  naklon %.0f sklon %.0f V %.1f klesani %.1f m/s\n",t,p.roll(),p.pitch(),p.speed(),p.v[0]*dd[0]+p.v[1]*dd[1]+p.v[2]*dd[2]);break;}
    }
    printf("   => max. chyba odhadu %.1f deg, min. vyska %.1f m, max |n| %.1f g\n",maxE,minH,maxN);
}
int main(int argc,char**argv){
    const char*only=nullptr; for(int i=1;i<argc;i++){ if(!strcmp(argv[i],"--sat"))g_sat=atof(argv[++i]); else if(!strcmp(argv[i],"--scale"))g_scale=atof(argv[++i]); else if(!strcmp(argv[i],"--gain"))g_gain=atof(argv[++i]); else if(!strcmp(argv[i],"--truth"))g_truth=true; else only=argv[i]; }
    auto want=[&](const char*id){return !only||!strcmp(only,id);};
    Plane hand; hand.v[0]=0; hand.h=1.8; Plane fly;
    auto launch=[&](int mode,double turn){ return [=](double t,const Plane&,In&i){ i.mode=mode; i.armed=t>4; i.thr=t>9?70:-100;
        if(t<10.3){i.held=true; if(t>6&&t<7.5)i.hw[2]=turn/1.5; if(t>8&&t<8.5)i.hw[1]=20; if(t>10)i.ha[0]=3.2;} }; };
    if(want("1"))run("1 hod z ruky, Vyrovnani",16,0.5,hand,launch(LVL,0));
    if(want("2"))run("2 hod z ruky, Vyrovnani+smer, po ARM otocka tela o 90",14,0.5,hand,launch(HDG,90));
    if(want("2b"))run("2b totez ve Vyrovnani",14,0.5,hand,launch(LVL,90));
    if(want("3"))run("3 pomaly hod 6 m/s, pilot drzi vyskovku 50 %",15,0.5,hand,[](double t,const Plane&,In&i){i.armed=t>4;i.thr=t>9?100:-100;if(t<10.3){i.held=true;if(t>10)i.ha[0]=2.0;} else i.ele=50;});
    auto loopS=[](int mode){return [mode](double t,const Plane&p,In&i){i.mode=mode;i.thr=100; if(t>3&&t<6)i.ele=60;};};
    Plane fast=fly; fast.v[0]=20;
    if(want("4"))run("4 premet ve Vypnuto, pak Vyrovnani",9,0.25,fast,[](double t,const Plane&,In&i){i.thr=100;i.mode=t<5.3?OFF:LVL; if(t>1&&t<4.6)i.ele=45;});
    if(want("5"))run("5 premet ve Vyrovnani (vyskovka 100 %)",8,0.25,fast,[](double t,const Plane&,In&i){i.thr=100;if(t>1&&t<5)i.ele=100;});
    if(want("6"))run("6 premet ve Vyrovnani+smer (vyskovka 100 %)",8,0.25,fast,[](double t,const Plane&,In&i){i.mode=HDG;i.thr=100;if(t>1.5&&t<5)i.ele=100;});
    if(want("7"))run("7 trojity vykrut ve Vypnuto, pak Vyrovnani",16,1,fast,[](double t,const Plane&p,In&i){static double sum=0; if(t<0.01)sum=0; sum+=p.w[0]*R2D*0.002; i.thr=50;i.mode=t<4.5?OFF:LVL; if(t>1&&sum<1040)i.ail=100;});
    Plane inv=fly; inv.euler(175*D2R,0,0); inv.h=80;
    if(want("8"))run("8 let na zadech -> Zachrana",8,0.25,inv,[](double t,const Plane&,In&i){i.mode=t<1?OFF:RESC;i.thr=40;i.ele=t<1?-25:0;});
    Plane invd=fly; invd.euler(178*D2R,-35*D2R,0); invd.h=80; invd.v[0]=16;
    if(want("9"))run("9 na zadech prid 35 dolu -> Zachrana",8,0.25,invd,[](double t,const Plane&,In&i){i.mode=RESC;i.thr=40;});
    if(want("9b"))run("9b na zadech prid 35 dolu -> Vyrovnani",8,0.25,invd,[](double t,const Plane&,In&i){i.mode=LVL;i.thr=40;});
    Plane dive=fly; dive.euler(0,-75*D2R,0); dive.h=120; dive.v[0]=28;
    if(want("10"))run("10 strmhlavy let 75 dolu 28 m/s -> Zachrana",7,0.25,dive,[](double t,const Plane&,In&i){i.mode=RESC;});
    Plane sp=fly; sp.h=150; sp.v[0]=6; 
    auto spin=[](int after){return [after](double t,const Plane&,In&i){i.thr=-100; if(t<4){i.mode=OFF;i.ele=100;i.rud=100;i.spin=t<3?0.25:0;} else i.mode=after;};};
    if(want("11"))run("11 vyvrtka -> Zachrana",12,0.5,sp,spin(RESC));
    if(want("11b"))run("11b vyvrtka -> Vypnuto, kniply na stred",12,0.5,sp,spin(OFF));
    if(want("12"))run("12 bez motoru, pilot drzi vyskovku 100 % (Vyrovnani)",12,0.5,fly,[](double t,const Plane&,In&i){i.ele=t>1?100:0;});
    if(want("13"))run("13 vypadek IMU na 1 s v naklonu 30 (Vyrovnani)",8,0.25,fly,[](double t,const Plane&p,In&i){i.thr=20;i.ail=t>0.5&&t<1.0?25:0; i.imu=!(t>1.0&&t<2.0);});
    if(want("14"))run("14 utazena zatacka 60, 8 s, pak pustit (Vyrovnani)",16,1,fast,[](double t,const Plane&p,In&i){i.thr=60; if(t>1&&t<9){i.ail=clampd((60-p.roll())*1.2+0.0,-80,80); if(fabs(i.ail)<6)i.ail=6; i.ele=25;}});
    if(want("15"))run("15 ztrata signalu v zatacce 45 s motorem",10,0.5,fly,[](double t,const Plane&p,In&i){i.thr=60;i.mode=t<3?LVL:NOLINK; if(t>0.5&&t<3){i.ail=clampd((45-p.roll()),-60,60);if(fabs(i.ail)<6)i.ail=6;i.ele=15;}});
    Plane kn=fly; kn.euler(85*D2R,5*D2R,0); kn.v[0]=18; kn.h=60;
    if(want("16"))run("16 let na nozi 85 -> pusteni kniplu (Vyrovnani)",8,0.5,kn,[](double t,const Plane&,In&i){i.thr=60;if(t<0.3)i.ail=6;});
    auto lz=[](int mode,double acc,double tq,double wait){ return [=](double t,const Plane&,In&i){ i.mode=mode;i.armed=t>1;i.thr=t>2?90:-100; if(t<3.3){i.held=true;if(t>3)i.ha[0]=acc;} i.rollMom=t>3.3?tq:0; }; };
    if(want("1b"))run("1b slaby hod 6 m/s, ruce pryc, Vyrovnani",12,0.5,hand,lz(LVL,2.0,0,0));
    if(want("1c"))run("1c totez Vyrovnani+smer",12,0.5,hand,lz(HDG,2.0,0,0));
    if(want("1d"))run("1d hod, moment motoru do naklonu, Vyrovnani",12,0.5,hand,lz(LVL,3.0,-0.12,0));
    if(want("1e"))run("1e totez Vyrovnani+smer",12,0.5,hand,lz(HDG,3.0,-0.12,0));
    Plane handDown=hand; handDown.euler(0,-10*D2R,0);
    if(want("1f"))run("1f hod pridi 10 dolu, Vyrovnani",12,0.5,handDown,lz(LVL,3.0,0,0));
    Plane handUp=hand; handUp.euler(0,30*D2R,0);
    if(want("1g"))run("1g hod pridi 30 nahoru, Vyrovnani",12,0.5,handUp,lz(LVL,3.0,0,0));
    Plane app=fly; app.v[0]=11; app.h=8; app.euler(8*D2R,-4*D2R,0);
    auto land=[](int mode){return [mode](double t,const Plane&p,In&i){i.mode=mode;i.thr=-100; i.ele=p.h<1.5?clampd((1.5-p.h)*30,0,45):0; i.rollMom=(t>2&&t<2.3)?0.3:0; };};
    if(want("18"))run("18 pristani s podrovnanim a poryvem, Vyrovnani",30,1,app,land(LVL));
    if(want("18b"))run("18b totez Vyrovnani+smer",30,1,app,land(HDG));
    if(want("18c"))run("18c totez Vypnuto (srovnani)",30,1,app,land(OFF));
    if(want("19"))run("19 klouzani 60 s ruce pryc, Vyrovnani+smer, poryvy",20,1,fly,[](double t,const Plane&p,In&i){i.mode=HDG;i.thr=0;i.rollMom=fmod(t,5)<0.3?0.3:0;});
    if(want("11c"))run("11c vyvrtka -> ztrata signalu",12,0.5,sp,spin(NOLINK));
    if(want("11d"))run("11d vyvrtka, ktera sama drzi (moment dal 2 s) -> Zachrana",12,0.5,sp,[](double t,const Plane&,In&i){i.thr=-100; i.spin=t<6?0.25:0; if(t<4){i.mode=OFF;i.ele=100;i.rud=100;} else i.mode=RESC;});
    if(want("10b"))run("10b strmhlavy let 28 m/s, Vyrovnani",7,0.25,dive,[](double t,const Plane&,In&i){i.mode=LVL;});
    if(want("13b"))run("13b vypadek IMU na 1 s, Zachrana",9,0.25,fly,[](double t,const Plane&p,In&i){i.thr=20;i.mode=t>0.9?RESC:LVL;i.ail=t>0.5&&t<1.0?25:0; i.imu=!(t>1.0&&t<2.0);});
    if(want("17"))run("17 zeme: ARM, otoceni modelu o 90, 5 s ceka (Vyr.+smer)",12,1,hand,[](double t,const Plane&,In&i){i.held=true;i.mode=HDG;i.armed=t>4;if(t>6&&t<8)i.hw[2]=45;});
    return 0; }
