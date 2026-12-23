#include "effect_fixture.hpp"
#include <algorithm>
#include <iostream>
using namespace effect_test;
int main(){
 auto map=Map(0);for(auto& cell:map.cells)cell.object='-';map.cells[20*5+2].object='$';map.cells[30*5+2].object='$';
 std::array<XHeroStatus,2> status{};Runtime runtime(map,true,status,LoadCollision);
 auto seen=[&](float z){const auto& draws=runtime.Draws();return std::any_of(draws.begin(),draws.end(),[&](const auto& d){return std::fabs(d.position.z-z)<.01f;});};
 runtime.SetEditorCameraZ(160);assert(!seen(820));runtime.SetEditorCameraZ(820);assert(seen(820)&&!seen(1220));
 runtime.SetEditorCameraZ(1220);assert(seen(1220)&&!seen(820));
 std::cout<<"PASS: editor camera refreshes visibility at distant rows\n";
}
