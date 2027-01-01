#include "../source/selection.h"
#include <cassert>

int main() {
    constexpr uint64_t model=0x9132B1FA6B156C7CULL;
    GarageList list;
    for (uint32_t key : {0x111u, 0x222u}) {
        list.observe(GarageList::item,key,model);
        list.observe(GarageList::make,model);
        list.observe(GarageList::label,model);
    }
    assert(list.ready());
    assert(list.snapshotKey(0)==0);
    assert(list.snapshotKey(1)==0);
    list.pageKeys={0x111u,0x222u};
    assert(list.snapshotKey(0)==0x111u);
    list.pageKeys={0x222u,0x111u};
    assert(list.snapshotKey(0)==0x222u);
    assert(list.snapshotKey(1)==0x111u);
    assert(list.snapshotKey(2)==0);
    list.pageKeys.clear();
    list.itemKeys[1]=list.itemKeys[0];
    assert(list.snapshotKey(0)==0);
    assert(list.snapshotKey(1)==0);
    GarageList page;
    page.observe(GarageList::make,model);
    page.observe(GarageList::label,model);
    page.pageKeys={0x333u};
    assert(page.snapshotKey(0)==0x333u);
    page.pageKeys.push_back(0x444u);
    assert(page.snapshotKey(0)==0);
}
