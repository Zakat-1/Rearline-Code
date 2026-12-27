// S-01. Coordinates in metres relative to the unloaded rear wheel.
static void scooterBody(Draw& d) {
    d.use(ink,Plastic).loft({{.17,.305,.08,.008},{.24,.289,.155,.05},{.59,.248,.18,.063},
        {.849,.24,.188,.064},{.957,.27,.174,.095},{1.024,.34,.145,.116},{1.038,.43,.06,.02}},false,.39);
    d.use(charcoal,Rubber).loft({{.166,.344,.074,.008},{.37,.319,.164,.018},{.78,.298,.186,.018},
        {.88,.304,.183,.017},{.945,.316,.145,.012}},false,.44);
    // Moulded floor, sill and central tunnel.
    for(double sign:{-1.,1.}){
        for(int i=0;i<31;++i){
            double x=.375+i*.016;
            d.use(0x39393b,Rubber).box({x,sign*.134,.354-.047*x},{.006,.084,.004});
        }
        d.use(tire,Rubber).path({{.25,sign*.151,.31},{.53,sign*.182,.285},{.878,sign*.19,.282},{.976,sign*.172,.328}},.009);
    }
    d.use(charcoal,Plastic).loft({{.37,.34,.06,.01},{.485,.351,.089,.033},{.805,.33,.083,.026},{.924,.336,.058,.02}},false,.42);
    // Engine cover, tail fairing, piping under the upholstery, and saddle.
    d.use(ink,Plastic).loft({{.30,.356,.109,.114},{.41,.335,.142,.124},{.575,.298,.167,.172},
        {.66,.263,.151,.202},{.697,.241,.119,.162}},true,.52);
    d.use(shell,Paint).loft({{-.215,.721,.006,.003},{-.179,.718,.113,.029},{-.067,.682,.169,.065},
        {.13,.644,.196,.103},{.289,.614,.191,.107},{.408,.625,.166,.077},{.476,.656,.134,.045},{.49,.681,.083,.01}},false,.61);
    d.use(black,Rubber).loft({{-.19,.754,.015,.006},{-.119,.754,.158,.016},{.116,.733,.189,.016},
        {.32,.707,.177,.015},{.478,.7,.134,.014},{.51,.71,.023,.005}},false,.58);
    d.use(0x232326,Cloth).loft({{-.198,.772,.014,.006},{-.166,.772,.124,.035},{-.09,.772,.17,.043},
        {.099,.762,.19,.049},{.278,.763,.177,.065},{.393,.765,.166,.075},{.474,.753,.141,.064},
        {.515,.733,.088,.035},{.522,.728,.006,.004}},false,.72,0,40);
    d.use(0x2d2b2e,Cloth).loft({{-.17,.797,.066,.002},{-.113,.804,.131,.011},{.085,.804,.138,.011},
        {.269,.813,.126,.017},{.376,.823,.109,.019},{.452,.808,.078,.01},{.465,.797,.01,.002}},false,.9);
    // Leg shield and the front apron.
    d.use(charcoal,Plastic).loft({{.237,.92,.119,.022},{.3,.953,.176,.095},{.437,.963,.173,.087},
        {.55,.97,.163,.08},{.697,.986,.111,.042}},true,.5);
    d.use(shell,Paint).loft({{.427,.971,.154,.039},{.482,.969,.182,.087},{.55,.977,.209,.118},
        {.669,.996,.228,.151},{.729,1.005,.217,.151},{.775,.999,.17,.113},{.79,1.005,.105,.032}},true,.63);
    d.use(shell,Paint).loft({{.703,1.047,.082,.046},{.753,1.088,.132,.096},{.813,1.079,.176,.108},
        {.887,1.043,.182,.123},{.965,.977,.165,.108},{1.001,.942,.143,.078},{1.021,.946,.039,.018}},true,.63,0,36);
    d.use(0x080a0c,Rubber).ball({1.191,0,.766},{.016,.031,.011},Rot::axis(Y,-.52));
    for(double side:{-1.,1.}){
        // Deep twin round openings with flared silver bezels.
        Vec axis=Vec{1,side*.11,.37}.unit(), edge=cross(Z,axis).unit(), up=cross(axis,edge);
        Vec p={1.212,.074*side,.833};
        d.use(shell,Paint).grid(12,40,[&](double u,double v) {
            double r=.054+.036*std::sin(u*pi*.72);
            return p+axis*(.002*std::sin(u*pi)-.098*u*u)
                +edge*(std::cos(v*2*pi)*r)+up*(std::sin(v*2*pi)*r*(1.025-.27*u*u));
        });
        d.use(0x141519,Plastic).grid(4,40,[&](double u,double v) {
            double r=.054-.007*u;
            return p-axis*(.032*u)+edge*(std::cos(v*2*pi)*r)+up*(std::sin(v*2*pi)*r*1.025);
        });
        d.use(0x040608,Rubber).tube(p-axis*.034,p-axis*.03,.047,.048,36);
        // The nose sweeps from the bridge between the lamps to a pointed wing.
        // Both vents are parameterized on the blade to follow its curvature.
        auto blade=[&](double u,double v){
            auto cubic=[&](Vec a,Vec b,Vec c,Vec e){
                double f=1-u;
                return a*(f*f*f)+b*(3*f*f*u)+c*(3*u*u*f)+e*(u*u*u);
            };
            Vec inner=cubic({1.237,0,.831},{1.242,0,.961},{1.101,.003,1.028},{.935,.161,1.012});
            Vec ridge=cubic({1.237,.006,.835},{1.226,.07,.967},{1.095,.114,1.052},{.935,.168,1.011});
            Vec outer=cubic({1.237,.011,.833},{1.224,.134,.987},{1.059,.208,.889},{.93,.185,1.009});
            Vec pt=lerp(lerp(inner,ridge,v),lerp(ridge,outer,v),v);
            pt.y*=side; return pt;
        };
        d.use(blue,Paint).grid(32,18,blade,side<0);
        d.grid(32,8,[&](double u,double v){
            Vec p0=blade(u,1.);
            double h=std::pow(std::sin(pi*u),4);
            return p0+Vec{-.044*v,side*(.014*std::sin(v*pi)-.031*v*v),-(.114*h+.011)*v};
        },side<0);
        d.grid(20,4,[&](double u,double v){return blade(1,u)+Vec{.013*v,-side*.026*v,-.035*v};});
        for(int j=0;j<3;++j){
            d.use(0x081531,Plastic).grid(12,4,[&](double u,double v){
                double w=(.065-.011*j)*std::sin(u*pi);
                return blade(.206+j*.129+u*.178,.16+.517*u+j*.013+(2*v-1)*w)+Vec{.002,side*.0006,.002};
            });
        }
        // Side inserts and fasteners.
        d.use(cobalt,Paint).loft({{.501,1.013,.003,.012},{.534,1.013,.024,.048},{.629,1.023,.033,.098},
            {.682,1.014,.029,.103},{.707,1.008,.019,.071},{.713,1.002,.007,.015}},true,.73,.208*side);
        d.use(blue,Paint).loft({{.535,.19,.006,.009},{.56,.19,.022,.045},{.627,.188,.028,.108},
            {.66,.184,.024,.108},{.67,.18,.006,.049}},true,.8,.186*side);
        for(double z:{.575,.662})d.screw({1.04,side*.24,z},Y*side,.008);
        for(double x:{.127,.246})d.screw({x,side*.211,.638},Y*side,.006);
        for(int i=0;i<7;++i)d.use(i<3?0x288ddf:white,Plastic).box({.101+i*.013,side*.193,.689-i*.001},{.009,.003,.012},Rot::axis(Y,.42));
        d.use(black,Steel).path({{.219,side*.121,.53},{.06,side*.123,.548},{-.239,side*.123,.579},
            {-.346,side*.125,.637},{-.469,side*.121,.754}},.013);
        d.use(black,Steel).tube({.023,side*.104,.561},{.023,side*.267,.561},.013);
        d.use(0x1265da,Paint).tube({.023,side*.208,.561},{.023,side*.31,.561},.019,.02,20);
        d.use(steel,Steel).tube({.023,side*.305,.561},{.023,side*.311,.561},.02);
        d.use(black,Rubber).tube({.023,side*.311,.561},{.023,side*.313,.561},.014);
        d.use(0x311c11,Plastic).tube({-.157,side*.091,.657},{-.157,side*.156,.657},.028);
        d.use(0xeb7725,Glass).ball({-.163,side*.153,.657},{.038,.026,.026});
    }
    d.use(blue,Paint).box({1.092,0,1.009},{.047,.042,.016},Rot::axis(Y,.332));
    d.use(ink,Plastic).tube({.873,.085,.936},{.863,.085,.937},.021);
    d.use(steel,Steel).tube({.867,.085,.937},{.861,.085,.938},.014);
    d.use(tire,Rubber).box({.86,.085,.938},{.003,.003,.015},Rot::axis(X,.36));
    for(int k=0;k<4;++k)d.use(charcoal,Rubber).box({.874-k*.003,-.062,.853+.008*k},{.025,.052,.004},Rot::axis(Y,.51));
    d.use(black,Steel).tube({-.469,-.123,.754},{-.469,.123,.754},.013);
    d.tube({-.253,-.123,.589},{-.253,.123,.589},.012);
    d.use(0xa61017,Glass).loft({{-.228,.662,.069,.021},{-.207,.663,.111,.038},{-.155,.674,.116,.044},{-.112,.688,.102,.017}},false,.53);
    d.use(0xfd352a,Lamp).box({-.226,0,.669},{.008,.169,.019},Rot::axis(Y,-.19));
    d.use(black,Steel).tube({.332,-.158,.23},{.332,.158,.23},.104,.104,24);
    d.use(ink,Steel).tube({.331,.14,.235},{.331,.195,.235},.101,.086,24);
    for(int i=0;i<12;++i){
        double a=i*pi/6;
        d.use(charcoal,Plastic).box(Vec{.331,.196,.235}+radial(a)*.055,{.042,.006,.012},Rot::axis(Y,-a-.39));
    }
    d.use(steel,Steel).path({{.61,-.137,.202},{.436,-.186,.151},{.271,-.175,.161}},.011);
}
static void scooterDrive(Draw& d,Vec axle){
    double h=axle.z;
    // Left CVT cover follows the rear axle, the expansion chamber is on the right.
    d.use(charcoal,Steel).loft({{-.103,h,.012,.017},{-.065,h,.048,.077},{.012,h,.058,.098},
        {.232,.261,.051,.081},{.344,.252,.058,.114},{.407,.25,.035,.086},{.455,.245,.01,.009}},false,.69,-.114,14);
    for(double x:{.015,.335}){
        d.use(ink,Steel).tube({x,-.15,h},{x,-.179,h},.075,.071,20);
        for(int i=0;i<6;++i)d.screw(Vec{x,-.18,h}+radial(i*pi/3)*.06,-Y);
    }
    d.use(ink,Steel).tube({.004,.104,h},{.32,.104,.23},.036,.077);
    d.use(steel,Mirror).path({{.441,.072,.244},{.478,.089,.194},{.46,.132,.17},{.429,.163,.161},{.329,.169,.159}},.019);
    d.use(silver,Mirror).loft({{-.124,h-.024,.017,.016},{-.057,h-.041,.031,.03},{.12,h-.071,.049,.043},
        {.309,.162,.034,.031},{.395,.16,.017,.018}},false,.89,.172,20);
    d.path({{-.124,.172,h-.024},{-.155,.173,h+.003},{-.156,.177,h+.022},{-.144,.184,h+.044},{-.096,.191,h+.069}},.016);
    Vec a{-.096,.191,h+.069},b{.175,.203,h-.02};
    d.use(ink,Cloth).tube(a,b,.034,.033,24);
    for(double u:{0.,.11,.82,.98}) d.use(steel,Mirror).tube(lerp(a,b,u),lerp(a,b,u+.035),.035);
    d.use(black,Rubber).tube(b,b+(b-a)*.024,.026);
}
