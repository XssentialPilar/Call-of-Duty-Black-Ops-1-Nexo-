// Match the short modal windows used for lobby options. One layout drives
// painting and pointer input on the same fitted 480-line canvas.
namespace Classic {
constexpr float edge=176.f, pitch=19.f, height=17.f;
struct Layout {
    const int rows;
    const bool warning;
    float top() const {return -(rows*pitch+(warning?171.f:130.f))*.5f;}
    float y(int i) const {return top()+(warning?102.f:61.f)+pitch*i;}
    float footer() const {return -top()-23.f;}
    int hit(float x,float py,bool edit=false,bool save=false) const {
        if(x< -edge || x>=edge)return -1;
        for(int i=0;i<rows;i++)if(py>=y(i) && py<y(i)+height)return i;
        if(py<footer()-14 || py>=footer()+6)return -1;
        if(x< -110)return 110;
        if(save && x>=-108 && x< -16)return 111;
        if(edit && x>=-14 && x<79)return 112;
        if(x>=81)return 113;
        return -1;
    }
    void frame(const char *heading) const {
        Party::modalFrame(-196,top(),392,-2*top());
        text(-edge,top()+26,heading,2*edge,.51f,false,6);
    }
    void choice(int i,bool hot,const char *caption,const char *value,bool toggle=false) const {
        box(-edge,y(i),edge*2,height,hot?1.f:.30f,hot?1.f:0.f);
        text(16-edge,y(i)+15,caption,*value?174:2*edge-28,.32f,hot);
        if(toggle)Party::optionValue(edge-6,y(i)+15,value,146,hot);
        else if(*value)text(edge-9,y(i)+15,value,144,.30f,hot,0,true,hot?1.f:.86f);
    }
    void finish(const char *hint,bool edit=false,bool save=false,bool forget=false) const {
        Party::drawHomeHelp(-edge,y(rows)+20,hint,int(edge*2),true);
        box(-edge,footer()-17,edge*2,1,.2f,1);
        char a[12]="Enter",b[12]="Esc",x[12]="F5",yKey[12]="F2";
        int p=bo1pad::host();
        if(p>=0){label(p,0,a);label(p,1,b);label(p,2,x);label(p,3,yKey);}
        auto btn=[&](int id,float left,float right,const char *sym,const char *title){
            if(hover==id)box(left,footer()-14,right-left,20,.19f,1);
            text(id==113?right:left,footer(),va("%s  %s",sym,title),right-left-3,.276f,false,0,id==113);
        };
        btn(110,-edge,-110,b,tr("Back","Atras"));
        if(save)btn(111,-108,-16,x,forget?tr("Forget","Olvidar"):tr("Save","Guardar"));
        if(edit)btn(112,-14,79,yKey,tr("Edit","Editar"));
        btn(113,81,edge,a,tr("Select","Elegir"));
    }
};
}