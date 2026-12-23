#pragma once

// The shelter is assembled in metres. Local +y points out through the door.
// Its wall planes, opening and entry line come from the authority's shape.
void Painting::cabin(bool occupied) const {
    namespace scale = earthmire::scale;
    const auto shape = scale::cabinShape(w,t);
    const std::array<bw::Point,4> normals{{{0,-1},{1,0},{0,1},{-1,0}}};
    const bw::Point front = normals.at(shape.doorSide);
    const bw::Point right{front.y,-front.x};
    auto vertex = [&](double x,double y,double h=0.) {
        return V{(x*right.x+y*front.x)/scale::tileM,
                 (x*right.y+y*front.y)/scale::tileM,h*scale::unitsPerM};
    };
    auto floorBounds = [&](bw::Point axis) {
        double a=(shape.xMin*axis.x+shape.yMin*axis.y)*scale::tileM;
        double d=(shape.xMax*axis.x+shape.yMax*axis.y)*scale::tileM;
        return std::make_pair(std::min(a,d),std::max(a,d));
    };
    auto [left,east] = floorBounds(right);
    auto [rear,entry] = floorBounds(front);
    const double centre=(east+left)*.5;
    const double sill=scale::sillM, eave=scale::wallHeightM, ridge=scale::ridgeHeightM;
    const double jamb=scale::doorWidthM*.5, lintel=sill+scale::doorHeightM;

    // Back, right, door and left walls. Each wall's station runs in metres
    // along its own bottom edge. Depth and lighting rotate with the model.
    auto wallPoint = [&](int side,double station,double h,double inward=0.) {
        switch(side){
            case 0:return vertex(station,rear+inward,h);
            case 1:return vertex(east-inward,station,h);
            case 2:return vertex(station,entry-inward,h);
            default:return vertex(left+inward,station,h);
        }
    };
    auto normalDepth = [&](int side) {
        const auto d=normals[side];
        const auto v=vertex(d.x,d.y);
        return lens.depth(v.x,v.y);
    };
    auto line = [&](V a,V d,Color color,double metres){
        segment(a,d,color,metres*scale::unitsPerM);
    };
    face({vertex(left,rear,sill),vertex(east,rear,sill),vertex(east,entry,sill),vertex(left,entry,sill)},0x756047);
    const int boards=std::max(4,int(std::round((east-left)/.26)));
    for(int i=0;i<boards;i++){
        const double x0=lerp(left,east,double(i)/boards);
        const double x1=lerp(left,east,double(i+1)/boards);
        Color shade=tint(0x8b7050,0xac9670,n(1203+i)*.85);
        face({vertex(x0,rear,sill),vertex(x1,rear,sill),vertex(x1,entry,sill),vertex(x0,entry,sill)},shade);
        line(vertex(x0,rear,sill),vertex(x0,entry,sill),0x67533c,.028);
    }

    // The opening is a gap through the wall courses. An unlatched leaf
    // folds against the inside of the left jamb and clears the passage.
    auto wall = [&](int side) {
        const bool endWall=side%2==0, near=normalDepth(side)>1e-7;
        const double lo=endWall?left:rear, hi=endWall?east:entry;
        const double top=occupied && near ? .29 : eave;
        const int courseCount=12;
        const double course=(eave-sill)/courseCount;
        V normal=vertex(normals[side].x,normals[side].y);
        const double sun=std::clamp(.5-.77*(normal.x+normal.y),.06,.94);
        Color timber=tint(paint.timber[0],paint.timber[1],sun);
        if(!near)timber=tint(timber,0x3d3c31,.22);
        auto strip = [&](double a,double d,double h0,double h1,Color color) {
            if(d<=a || h1<=h0)return;
            face({wallPoint(side,a,h0),wallPoint(side,d,h0),wallPoint(side,d,h1),wallPoint(side,a,h1)},color);
        };
        auto beam = [&](double a,double d,double h,Color color,double width) {
            line(wallPoint(side,a,h),wallPoint(side,d,h),color,width);
        };
        auto panel = [&](double a,double d,double base,double limit) {
            limit=std::min(limit,top);
            if(limit<=base || d<=a)return;
            if(base<sill){
                strip(a,d,base,std::min(limit,sill),0x625e4f);
                for(double u=a+.24;u<d-.08;u+=.49)
                    line(wallPoint(side,u-.035,.015),wallPoint(side,u,.083),0x898574,.036);
            }
            for(int j=0;j<courseCount;j++){
                const double bottom=sill+j*course;
                const double h0=std::max(base,bottom), h1=std::min(limit,bottom+course);
                if(h1<=h0)continue;
                Color bark=tint(timber,0x4a4437,.07+.15*n(1261+j*5+side));
                strip(a,d,h0,h1,bark);
                if(bottom>=base){
                    strip(a,d,bottom,std::min(h1,bottom+.036),tint(bark,0x453e31,.62));
                    if(h1>bottom+.09)
                        beam(a,d,bottom+.083,tint(bark,0xcfb58a,.28),.026);
                    if(d-a>.84 && j%3==1){
                        double grain=lerp(a,d,.19+.32*n(1211+side+j));
                        beam(grain,std::min(d-.06,grain+.37+.22*n(1205+j)),bottom+.12,
                             tint(bark,0x524735,.36),.017);
                    }
                }
            }
        };
        const int worldSide=(shape.doorSide + side + 2)%4;
        if(shape.doorMask & (1<<worldSide)){
            panel(lo,-jamb,0,top); panel(jamb,hi,0,top); panel(-jamb,jamb,lintel,top);
            // Sill and inner reveals have thickness; there is air between them.
            face({wallPoint(side,-jamb,sill,-.075),wallPoint(side,jamb,sill,-.075),
                  wallPoint(side,jamb,sill,.15),wallPoint(side,-jamb,sill,.15)},0xc5ae83);
            for(int sign:{-1,1}){
                const double x=sign*jamb;
                const double h=std::min(lintel,top);
                face({wallPoint(side,x,sill),wallPoint(side,x,sill,.135),
                      wallPoint(side,x,h,.135),wallPoint(side,x,h)},sign<0?0x705941:0x926f4f);
                strip(std::min(x,x+sign*.125),std::max(x,x+sign*.125),sill,h,
                      sign<0?tint(timber,0xc7ac80,.16):tint(timber,0x584939,.13));
            }
            if(top>lintel){
                strip(-jamb-.14,jamb+.14,lintel,std::min(top,lintel+.17),0xb59b72);
                beam(-jamb-.14,jamb+.14,lintel+.028,0x514935,.035);
            }
        }else if(side==1 || side==3){
            const double mid=lerp(lo,hi,.53);
            const double a=mid-.37,d=mid+.37,bottom=sill+1.10,cap=bottom+.63;
            panel(lo,a,0,top);panel(d,hi,0,top);panel(a,d,0,bottom);panel(a,d,cap,top);
            if(top>cap){
                face({wallPoint(side,a,bottom,.095),wallPoint(side,d,bottom,.095),
                      wallPoint(side,d,cap,.095),wallPoint(side,a,cap,.095)},0x484d40);
                face({wallPoint(side,mid+.025,bottom+.015,.085),wallPoint(side,d-.025,bottom+.015,.085),
                      wallPoint(side,d-.025,cap-.035,.085),wallPoint(side,mid+.025,cap-.035,.085)},
                     tint(0x677064,0x939580,sun*.5));
                beam(a-.075,d+.075,bottom,0xb4976b,.075);
                line(wallPoint(side,mid,bottom),wallPoint(side,mid,cap),0x6a583f,.054);
            }
        }else panel(lo,hi,0,top);

        if(endWall && top==eave){
            const auto peak=vertex(centre,side==2?entry:rear,ridge);
            face({wallPoint(side,lo,eave),wallPoint(side,hi,eave),peak},tint(timber,0x564b39,.18));
            for(double z=eave+.16;z<ridge-.07;z+=.18){
                double f=(z-eave)/(ridge-eave);
                beam(lerp(lo,centre,f),lerp(hi,centre,f),z,tint(timber,0x554534,.46),.035);
            }
            line(wallPoint(side,centre,eave),peak,0x76614a,.115);
            line(wallPoint(side,lo+.12,eave+.045),wallPoint(side,hi-.12,eave+.045),0xb6996e,.105);
        }
    };
    std::array<int,4> walls{{0,1,2,3}};
    std::stable_sort(walls.begin(),walls.end(),[&](int a,int d){return normalDepth(a)<normalDepth(d);});
    for(int side:walls)if(normalDepth(side)<=1e-7)wall(side);
    // Full-length rush pallet and shelf stay attached to the back of the room.
    const double bedX=left+.19, bedY=rear+.21;
    face({vertex(bedX,bedY,.15),vertex(bedX+.72,bedY,.15),
          vertex(bedX+.72,bedY+1.84,.15),vertex(bedX,bedY+1.84,.15)},0xac9364);
    for(int i=0;i<16;i++){
        double y=bedY+.06+i*.112;
        line(vertex(bedX+.025,y,.16),vertex(bedX+.69,y+.018,.16),i%4==0?0x796946:0xc2aa75,.021);
    }
    face({vertex(bedX+.075,bedY+.06,.195),vertex(bedX+.64,bedY+.06,.19),
          vertex(bedX+.61,bedY+.36,.23),vertex(bedX+.08,bedY+.34,.22)},0x797e63);

    const double shelfX=east-.67, shelfY=rear+.12;
    for(double x:{shelfX,shelfX+.46})line(vertex(x,shelfY+.23,.13),vertex(x,shelfY+.23,.82),0x665039,.075);
    face({vertex(shelfX-.07,shelfY,.85),vertex(shelfX+.56,shelfY,.85),
          vertex(shelfX+.56,shelfY+.34,.85),vertex(shelfX-.07,shelfY+.34,.85)},0x9e825e);
    int stacks=0;
    for(const auto& [item,stock]:t.stores){
        if(stock.empty() || stacks==3)continue;
        double y=shelfY+.045+stacks++*.104;
        if(item=="log" || item=="branch")line(vertex(shelfX,y,.92),vertex(shelfX+.50,y,.92),
                                               item=="log"?0xbd9b70:0x9c8960,.088);
        else{
            auto p=vertex(shelfX+.19,y,.954);auto q=at(p.x,p.y,p.z);
            b.oval(q,.087*scale::unitsPerM*lens.z,.093*scale::unitsPerM*lens.z,0xa27351);
        }
    }

    auto leaf=[&](double u,double h){return vertex(-jamb-.115,entry-.05-u,h);};
    const double leafTop=sill+scale::doorHeightM-.05;
    face({leaf(0,sill+.018),leaf(.93,sill+.018),leaf(.93,leafTop),leaf(0,leafTop)},0x826648);
    for(int i=1;i<5;i++)line(leaf(.186*i,sill+.038),leaf(.186*i,leafTop-.035),0x64503b,.024);
    line(leaf(.065,.36),leaf(.84,1.64),0xa48962,.109);
    for(int side:walls)if(normalDepth(side)>1e-7)wall(side);
    if(occupied)return;

    // Split shakes overlap in courses; the scale of a single shake does not
    // change when the cabin footprint fits a tighter existing homestead.
    const double over=.09, backEave=rear-over, frontEave=entry+over;
    const double longSide=frontEave-backEave;
    const int shingles=std::max(6,int(std::round(longSide/.32)));
    std::array<int,2> slopes{{-1,1}};
    if(normalDepth(3)>normalDepth(1))std::swap(slopes[0],slopes[1]);
    for(int sign:slopes){
        const double edge=sign<0?left-over:east+over;
        auto roof=[&](double pitch,double y){
            return vertex(lerp(centre,edge,pitch),y,lerp(ridge,eave,pitch));
        };
        const Color cool=sign>0?paint.roof[1]:paint.roof[0];
        const Color warm=sign>0?paint.roof[3]:paint.roof[2];
        face({roof(0,backEave),roof(1,backEave),roof(1,frontEave),roof(0,frontEave)},cool);
        for(int row=5;row>=0;--row){
            const double low=row/6.,high=(row+1)/6.;
            const double offset=row%2==0?.46:0.;
            for(int col=-1;col<shingles;col++){
                const double a=std::max(backEave,backEave+longSide*(col+offset)/shingles);
                const double d=std::min(frontEave,backEave+longSide*(col+1+offset)/shingles);
                if(d<=a)continue;
                Color wood=tint(cool,warm,.10+.79*n(190+col+row*25));
                face({roof(low,a),roof(high,a),roof(high,d),roof(low,d)},wood);
                line(roof(high,a),roof(high,d),tint(wood,0x374336,.65),.035);
                if(n(1837+row*23+col)>.58 && d-a>.16)
                    line(roof(low+.033,a+.076),roof(high-.027,a+.086),tint(wood,0xb5ab8a,.33),.022);
            }
        }
        line(roof(1,backEave),roof(1,frontEave),0x584936,.105);
        line(roof(0,frontEave),roof(1,frontEave),0xad936c,.095);
        line(roof(0,backEave),roof(1,backEave),0x8b7557,.09);
    }
    line(vertex(centre,backEave,ridge),vertex(centre,frontEave,ridge),0xa29879,.09);
}
