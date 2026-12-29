// Run only in an isolated temporary directory via validate_campaign_disk.py.
#ifdef NDEBUG
#error Enable assertions for the campaign disk fixture.
#endif
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <game_mp/bo1_checkpoint_disk.h>
#include <cassert>
#include <filesystem>
#include <fstream>
using namespace checkpoint;

namespace {
std::vector<std::uint8_t> fixture(Resources& refs, unsigned tick) {
    // The only typed section consumed in the disk reader is the world owner catalog.
    // Other sections are opaque fixture bytes. No game runtime or user save is used.
    std::vector<std::uint8_t> world, catalog;
    auto put=[&](unsigned x){
        for(unsigned i=0;i<4;++i) world.push_back(std::uint8_t(x>>(8*i)));
    };
    std::vector<ResourceDescriptor> owners{{ResourceKind::Entity,ResourceOwner::Entity,0,0}};
    FieldWriter writer(catalog,refs);
    ResourceCatalogFields(writer,owners);
    put(1);
    put(0);put(0);put(0);put(1);world.push_back(0);
    put(8);put(0);put(0);put(static_cast<unsigned>(catalog.size()));
    world.insert(world.end(),catalog.begin(),catalog.end());
    Image image{{0x6bu,0x4f4u,2u},tick,{}};
    for(unsigned i=0;i<6;++i) {
        auto section=static_cast<SectionId>(i);
        image.sections.push_back({section,section==SectionId::World?world:std::vector<std::uint8_t>{7}});
    }
    std::vector<std::uint8_t> out;std::string error;
    assert(Encode(image,out,error));
    return out;
}
}
int main(int argc,char** argv) {
    assert(argc==2);
    const disk::Paths paths(".");
    const disk::Slot slot{0,0,3,{1,-2,3},{0x6bu,0x4f4u,2u}};
    assert(disk::MapIndex("cuba")==0 && disk::MapIndex("VORKUTA")==2);
    assert(disk::MapIndex("frontend")==-1 && disk::MapIndex("zombie_theater")==-1);
    assert(disk::MapIndex("cuba;quit")==-1);
    // Vorkuta with an old profile. An explicit Recruit choice is 0, not "missing".
    using namespace checkpoint::campaign;
    assert(resumeSkill(-1,2,"3300000000000000000000000")==2);
    assert(resumeSkill(-1,2,"2004")==1); // Don't borrow a later mission's record.
    assert(resumeSkill(-1,2,"0100")==0);
    assert(resumeSkill(-1,2,"4")==3);
    assert(resumeSkill(-1,2,nullptr)==1 && resumeSkill(-1,0,"4000")==1);
    for(int skill=0;skill<4;++skill) {
        assert(resumeSkill(skill,2,"4400")==skill);
        assert(resumeSkill(skill,0,"")==skill);
    }
    for(int level=0;level<int(levelCount);++level) {
        assert(mission(level)==level && canResume(level,level,level));
        if(level) {
            assert(!canResume(level-1,level,level)); // Earlier mission replay.
            assert(canResume(level,level-1,level)); // Save preceded config update.
            assert(canResume(level,level,level-1)); // Config recovered from backup.
        }
    }
    assert(!canResume(2,2,3) && !canResume(2,2,-1) && !canResume(2,2,51));
    disk::Saved saved;
    Resources refs;
    refs.BindScript(423,19);
    if(!std::strcmp(argv[1],"write")){
        assert(std::filesystem::create_directory("players"));
        assert(!disk::Read(paths.current,0,saved));
        assert(disk::Stage(paths,slot,fixture(refs,10),refs));
        assert(!disk::Read(paths.current,0,saved)); // No implicit commit
        assert(disk::Promote(paths));
        auto next=slot;
        next.saveId=-1;
        assert(!next.valid());
        next.saveId=0x40000000;
        assert(!next.valid());
        next.saveId=6;
        assert(disk::Stage(paths,next,fixture(refs,20),refs));
        assert(disk::Promote(paths));
        assert(disk::Stage(paths,slot,fixture(refs,30),refs)); // Simulate quit after prepare
        return 0;
    }
    assert(!std::strcmp(argv[1],"read"));
    assert(!disk::Read(paths.current,1,saved)); // A completed mission wins
    assert(disk::Read(paths.current,0,saved));
    assert(saved.slot.map==0 && saved.slot.skill==3 && saved.slot.origin[1]==-2);
    assert(saved.slot.saveId==6 && saved.image==fixture(refs,20));
    assert(saved.refs.entries.size()==1 && !saved.refs.entries[0].pointer);
    assert(saved.refs.entries[0].kind==ResourceKind::Entity);
    assert(saved.refs.DecodeScript(19)==1); // Never reuse the old VM's native ID
    Image decoded;std::string error;
    assert(!Decode(saved.image,{1,2,2},decoded,error));
    assert(disk::Read(paths.previous,0,saved) && saved.image==fixture(refs,10));
    std::fstream stream(paths.current,std::ios::binary|std::ios::in|std::ios::out);
    stream.seekg(-1,std::ios::end);
    const char x=char(stream.get()^0x01);
    stream.seekp(-1,std::ios::end);stream.put(x);stream.close();
    assert(!disk::Read(paths.current,0,saved));
    assert(disk::Read(paths.previous,0,saved));
    auto invalid=slot;invalid.skill=4;
    assert(!disk::Stage(paths,invalid,fixture(refs,40),refs));
    assert(!disk::Promote(paths)); // A previous process cannot leave an armed save
    assert(disk::Select(paths,0,saved) && saved.fromBackup);
    assert(saved.slot.saveId==0 && saved.image==fixture(refs,10));
    // Replacing the broken primary must leave the last good backup intact.
    auto vorkuta=slot;
    vorkuta.map=vorkuta.progress=vorkuta.skill=2;
    assert(disk::Stage(paths,vorkuta,fixture(refs,40),refs));
    assert(disk::Promote(paths,saved.fromBackup));
    assert(disk::Select(paths,2,saved) && !saved.fromBackup);
    assert(saved.slot.skill==2 && saved.slot.map==2 && saved.image==fixture(refs,40));
    assert(disk::Read(paths.previous,0,saved) && saved.image==fixture(refs,10));
    assert(disk::Retire(paths));
    assert(!disk::Read(paths.current,0,saved)&&!disk::Read(paths.previous,0,saved));
    assert(disk::Read(paths.previous+".old",0,saved));
}
