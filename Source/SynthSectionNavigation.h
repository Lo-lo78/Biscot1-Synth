#pragma once
namespace biscot {
// Stable historical group indices: Digi 4, Fragments 13. Neither is a synth section.
constexpr bool isSynthSection(int g) noexcept {return g>=0&&g<13&&g!=4;}
constexpr int adjacentSynthSection(int group,int direction) noexcept {
 if(!isSynthSection(group)||(direction!=1&&direction!=-1))return group;
 int next=group+direction;if(next==4)next+=direction;
 return isSynthSection(next)?next:group;
}
}
