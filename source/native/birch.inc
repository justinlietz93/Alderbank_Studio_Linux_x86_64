// Member functions of Painting. Each tree part is placed in metres from the
// same permanent root used by access checks and by the felled stump.
void birch(bool cut)const{
    using namespace earthmire::scale;
    const auto tree=treeShape(w,t);
    const double h=tree.heightM,r=tree.crownRadiusM,d=tree.trunkRadiusM;
    const double px=lens.z*unitsPerM;
    auto project=[&](V m){return at(tree.offsetX+m.x/tileM,tree.offsetY+m.y/tileM,m.z*unitsPerM);};
    auto stick=[&](V begin,V end,double width,Color shade){
        b.stroke(project(begin),project(end),shade,std::max(.65,width*px));
    };
    // Fixed woody structure with a slightly crooked, tapered leader. A
    // triangular pocket of bark below each fork breaks up the white trunk.
    auto bole=[&](V begin,V end,double lower,double upper,Color light,Color dark){
        const P a=project(begin),v=project(end);
        lower*=px;upper*=px;
        b.fill({{a.x-lower,a.y},{a.x+lower,a.y},{v.x+upper,v.y},{v.x-upper,v.y}},light);
        b.fill({{a.x+lower*.18,a.y},{a.x+lower,a.y},{v.x+upper,v.y},{v.x+upper*.35,v.y}},dark);
    };
    const Color bark=tree.young?0xb2ab87:0xd9d4ba;
    const Color barkShade=tree.young?0x777b64:0x899180;
    const double lean=(n(94)-.49)*r*.33, sweep=(n(96)-.49)*r*.32;
    const std::array<V,5> spine{{{0,0,0},{lean*.06,sweep*.09,1.3},
        {lean*.37,-sweep*.14,h*.42},{lean*.55,sweep*.56,h*.67},{lean,sweep,h*.925}}};
    const std::array<double,5> girth{{tree.rootRadiusM,d,d*.76,d*.42,d*.09}};
    const auto foot=project(spine[0]);
    b.oval(foot,tree.rootRadiusM*px,std::max(.95,tree.rootRadiusM*px*lens.rise/lens.along),0x5e604e);
    for(int j=0;j<4;j++)bole(spine[j],spine[j+1],girth[j],girth[j+1],j==0&&tree.young?0x847b62:bark,barkShade);
    if(!tree.young){
        // Old basal bark breaks into vertical plates before becoming pale
        // and papery farther up the living trunk.
        const double x=foot.x,y=foot.y,width=tree.rootRadiusM*px;
        b.fill({{x-width,y},{x-width*.76,y-.54*px},{x-width*.52,y-.31*px},
                {x-width*.32,y-.69*px},{x-width*.20,y-.18*px},
                {x+width*.02,y-.36*px},{x+width*.11,y}},0x777967);
        b.fill({{x+width*.23,y},{x+width*.37,y-.29*px},
                {x+width*.60,y-.18*px},{x+width*.75,y-.48*px},
                {x+width*.76,y-.09*px},{x+width,y}},0x676d5e);
        b.stroke({x-width*.55,y-.06*px},{x-width*.41,y-.34*px},0x929180,.036*px);
    }
    for(int i=0;i<(tree.young?7:16);i++){
        const int course=i<4?0:(i<10?1:2);
        double u=course==0?(.09+i*.22):(course==1?(.1+(i-4)*.15):(.1+(i-10)*.15));
        P low=project(spine[course]),high=project(spine[course+1]);
        const double x=lerp(low.x,high.x,u),y=lerp(low.y,high.y,u);
        const double radius=lerp(girth[course],girth[course+1],u)*px;
        const double side=i%3==1?1.:-1.;
        b.fill({{x+side*radius*.94,y},{x+side*radius*.31,y-.025*px},
                {x-side*radius*.19,y-.005*px},{x+side*radius*.61,y+.045*px}},0x565a4e);
        if(!tree.young && i%4==0)b.stroke({x-radius*.70,y+.081*px},{x+radius*.12,y+.044*px},0xe4dec7,.04*px);
    }
    // The loose ends are at reachable height, even under a ten-metre tree.
    for(int i=0;i<bw::available(w,t);i++){
        const double a=n(i+511)*tau, length=.28+.32*n(i+523);
        const double dx=std::cos(a)*length,dy=std::sin(a)*length,base=.28+i*.135;
        stick({lean*.02,sweep*.02,base},{dx*.57,dy*.57,base+.11},.045,0x676149);
        stick({dx*.57,dy*.57,base+.11},{dx,dy,base+.33},.03,0xa29a77);
        stick({dx*.57,dy*.57,base+.11},{dx*.86-dy*.16,dy*.86+dx*.16,base+.15},.027,0x8b8263);
    }

    struct Bough{V tip;double width,up,down;int salt;};
    std::array<Bough,13> foliage{};
    const int count=tree.young?8:13;
    const double swivel=n(42)*tau;
    for(int i=0;i<count;i++){
        const double f=double(i)/(count-1);
        const bool crownTip=i==count-1;
        const double azimuth=swivel+i*2.39996+(n(74+i)-.5)*.38;
        const double middle=1.-std::abs(2.*f-1.);
        const double width=crownTip?r*.27:r*(.32+.11*middle)*(.89+.11*n(i+381));
        const double reach=crownTip?r*.025:(r-width)*(.91-.35*f);
        const double centre=crownTip?.94:(.44+f*.48+.016*(n(i+61)-.5));
        V tip{std::cos(azimuth)*reach+lean*f*.42,std::sin(azimuth)*reach+sweep*f*.42,centre*h};
        V joint{lean*centre*.65,sweep*centre*.55,(centre-(.12+.06*n(i+71)))*h};
        V fork{lerp(joint.x,tip.x,.68),lerp(joint.y,tip.y,.68),lerp(joint.z,tip.z,.60)};
        const double girth=d*(.43-.20*f);
        bole(joint,fork,girth,girth*.43,tree.young?0x9c987c:0xb4b69c,barkShade);
        stick(fork,tip,girth*.65,0x7c8168);
        const double tx=tip.x+.24*width*std::cos(azimuth+.72);
        const double ty=tip.y+.24*width*std::sin(azimuth+.72);
        stick(fork,{tx,ty,tip.z-.07*h},.045,0x87866b);
        foliage[i]={tip,width,crownTip?h-tip.z:h*(.067+.025*middle),
                        h*(.066+.040*middle),440+i*39};
    }

    std::stable_sort(foliage.begin(),foliage.begin()+count,[&](const auto& a,const auto& other){
        return lens.depth(a.tip.x,a.tip.y)<lens.depth(other.tip.x,other.tip.y);
    });
    const std::array<std::array<Color,5>,4> palettes{{
        {{0x3c533d,0x506640,0x6a7b47,0x849453,0xaeba74}},
        {{0x555d39,0x6a7442,0x82864c,0xa29d59,0xb9ac6d}},
        {{0x405840,0x576f48,0x718651,0x91a167,0xb2bc7a}},
        {{0x505a38,0x697240,0x82884a,0x9c9957,0xb9ad6a}}}};
    const auto& palette=palettes[int(n(18)*4)];
    b.canopy=true;
    // One airy connected interior ties sprays to the main leader. The outer
    // shoots still have sky holes, particularly around the lower boughs.
    const auto middle=project({lean*.58,sweep*.34,h*.73});
    const double half=r*px*(tree.young?.38:.49),rise=h*px;
    if(!cut && !b.leafInsideOpening(middle,half,.22*rise)){
        auto leafPoint=[&](double x,double dy){return P{middle.x+x*half,middle.y+dy*rise};};
        b.fill({leafPoint(-.14,.230),leafPoint(-.73,.170),leafPoint(-.46,.115),
                leafPoint(-1.,.087),leafPoint(-.66,.046),leafPoint(-.89,-.016),
                leafPoint(-.56,-.072),leafPoint(-.68,-.099),leafPoint(-.23,-.170),
                leafPoint(.22,-.184),leafPoint(.54,-.121),leafPoint(.42,-.093),
                leafPoint(.88,-.052),leafPoint(.68,.003),leafPoint(.97,.066),
                leafPoint(.54,.081),leafPoint(.62,.144),leafPoint(.20,.148)},palette[0]);
    }
    for(int i=0;i<count;i++){
        const auto& lobe=foliage[i];
        const auto q=project(lobe.tip);
        const double rx=lobe.width*px,top=lobe.up*px,bottom=lobe.down*px;
        if(q.x+rx<0||q.x-rx>b.image.width||q.y+bottom*1.28<0||q.y-top>b.image.height)continue;
        if(b.leafInsideOpening(q,rx,(top+bottom)*.5))continue;
        // Birch twigs form loose shelves. Their leeward ends hang in narrow
        // tassels. Keep each spray asymmetric and allow light between tips.
        const double outward=(lobe.tip.x*lens.c-lobe.tip.y*lens.s)>=0?1.:-1.;
        auto spray=[&](double x,double y){return P{q.x+x*rx*outward,q.y+y*(y<0?top:bottom)};};
        const double sway=.06*(n(lobe.salt)-.5),side=.75+.15*n(lobe.salt+1);
        Poly rim{spray(-side,.01),spray(-.68,-.35),spray(-.74,-.54),
                 spray(-.41,-.68),spray(-.32,-.90),spray(-.06+sway,-1.),
                 spray(.23,-.78),spray(.39,-.84),spray(.70,-.47),
                 spray(.80,-.49),spray(.98,-.13),spray(.84,.09),
                 spray(.94,.43),spray(.67,.35),spray(.74,.73),
                 spray(.49,.58),spray(.42,.88),spray(.17,.66),
                 spray(-.10,.81),spray(-.38,.52),spray(-.55,.57)};
        if(cut){
            b.stroke(rim[3],rim[4],palette[3],.045*px);
            continue;
        }
        const Color main=tint(palette[1],palette[2],.17+.23*n(lobe.salt+2));
        b.fill(rim,main);
        b.fill({rim[11],rim[12],rim[13],rim[14],rim[15],rim[16],rim[17],rim[18],
                rim[19],spray(-.30,.26),spray(.08,.45),spray(.39,.22),
                spray(.48,.27),spray(.59,.04)},palette[0]);
        b.fill({rim[1],rim[2],rim[3],rim[4],rim[5],rim[6],rim[7],rim[8],
                spray(.39,-.39),spray(.26,-.20),spray(.12,-.26),spray(-.06,-.03),
                spray(-.22,-.15),spray(-.51,-.02),spray(-.42,-.24)},palette[2+(i%4==0)]);
        if(i%3!=1){
            b.fill({spray(.62,.31),spray(.70,.39),spray(.76,.79),
                    spray(.69,1.11),spray(.67,.75),spray(.59,.65)},main);
            b.fill({spray(.32,.52),spray(.43,.57),spray(.48,.84),
                    spray(.37,1.22),spray(.35,.96),spray(.31,.88)},palette[1]);
            b.stroke(spray(.41,.88),spray(.38,1.28),palette[1],.031*px);
        }
        for(int j=0;j<5;j++){
            const double x=(n(lobe.salt+14+j)-.5)*1.18;
            const double y=-(.19+n(lobe.salt+22+j)*.39);
            b.fill({spray(x-.13,y),spray(x-.03,y-.08),spray(x+.11,y-.09),
                    spray(x+.06,y-.02),spray(x-.05,y+.02)},palette[3+(j%3==0)]);
        }
    }
    b.canopy=false;
}
void stump()const{
    using namespace earthmire::scale;
    const auto tree=treeShape(w,t);
    const double px=lens.z*unitsPerM;
    const double height=tree.young?.22:.38;
    const double cutRadius=tree.trunkRadiusM*1.23;
    const auto base=at(tree.offsetX,tree.offsetY);
    const auto top=at(tree.offsetX,tree.offsetY,height*unitsPerM);
    const double bottomR=tree.rootRadiusM*px,topR=cutRadius*px;
    b.fill({{base.x-bottomR,base.y},{top.x-topR,top.y},{top.x+topR,top.y},{base.x+bottomR,base.y}},
           tree.young?0x88866a:0xafa993);
    b.fill({{base.x,base.y},{top.x+topR*.3,top.y},{top.x+topR,top.y},{base.x+bottomR,base.y}},0x777b65);
    const double cutTilt=std::max(.8,topR*lens.rise/lens.along);
    b.oval(top,topR,cutTilt,0xc6a678);
    b.oval(top,topR*.72,cutTilt*.69,0x977954);
    b.oval(top,topR*.52,cutTilt*.49,0xcdaf7d);
    for(int i=0;i<4;i++){
        const double a=n(90+i)*tau;
        double dx=std::cos(a)*tree.rootRadiusM*1.65/tileM,dy=std::sin(a)*tree.rootRadiusM*1.65/tileM;
        segment({tree.offsetX+dx,tree.offsetY+dy},{tree.offsetX+dx+.039,tree.offsetY+dy+.025},0xc4b28a,1.);
    }
}
