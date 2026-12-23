#pragma once
#include <algorithm>
#include <cstdint>
#include <iterator>

namespace zpefm {

// Loose prop_am_rub_cardboard cartons in the ViceHook 0.15.0 spawn list.
// Velocity impulses can fragment these before they clear the ground.
inline bool looseCarton(uint64_t key) {
    constexpr uint64_t cartons[]={
        0x678997C131F942D4ull,0xFA55238B2E8E9AD6ull,0xE03C2710556E0C14ull,0xF9E65DECA688C78Cull,
        0x43DB070ABE9D5F8Full,0x3CE899A2722F27A8ull,0xA5630E1277E6CDACull,0x001DD5086B8F3B20ull,
        0xB0E37A1D7C464881ull,0xC91D505965046654ull,0x9380AD146791A33Bull,0x41E54C320DEE13F8ull,
        0x6CF8F3B81798AA8Eull,0x6A8C3BC5C6CBF95Bull,0x8D172DB8D1BAEE58ull,0xCC7D0558FFEBA9F9ull,
        0x3F3DD97448DC08EEull,0x3419740AA33B2F4Cull,0x48444BFC042CB99Full,0x373D6AD7E1057254ull,
        0xD449CFB539A1D1DFull,0x4D71D4998DC6556Dull,
    };
    return std::find(std::begin(cartons),std::end(cartons),key)!=std::end(cartons);
}

// ViceHook 0.15.0 menu/spawnlist.h, aircraft, military and police models.
// Leave space for rotors and wings. The distances are gameplay offsets,
// not dimensions reported by the engine.
constexpr uint64_t policeMaverick=0x58FC7079F9A30ABAull;
inline float aircraftClearance(uint64_t key) {
    switch (key) {
        case policeMaverick:
        case 0x964E35F77D2E6F77ull: // buzzard
        case 0x7261F9EAA39B720Eull: // maverick
        case 0xA71A14DE62ABC578ull: // seasparrow
        case 0x1B71D2901009EB57ull: // supervolito
        case 0x82DB2B6C2C21A79Aull: // swift
        case 0xD1AC77F0E14DBC67ull: // volatus
        case 0xA10BB1F7EDA7D841ull: // 216cstreamer
        case 0xAFBE251620DAF34Dull: // dodo
        case 0xA44599A225B944EEull: // duster
        case 0x01707A893E970344ull: // duster2
        case 0xF9C61F0E90752BEDull: // mallard
        case 0x67A1CBFE0ADDFD54ull: // mammatus
            return 14.f;
        case 0x27169B29EB40B641ull: // cargobob
        case 0x8BE72B3190F3264Eull: // valkyrie
        case 0x6C0088BE0B1440A1ull: // lazer
        case 0xBDA59CADE99A8DD5ull: // dzy
        case 0xA63BAA8E11CBBCFFull: // dzy200
        case 0x82626DC593D0A997ull: // dzy80
        case 0xE083106878133705ull: // nimbus
        case 0xA12D0ADFB58E0BC1ull: // shamal
            return 20.f;
        case 0x719E595BD68E4625ull: // jet
        case 0xC4B9356855245200ull: // jet2
            return 40.f;
        default: return 0.f;
    }
}

inline bool policeAircrew(uint64_t key) {
    // Generic s_m_x_*_policehelicopter_00 crews from the same spawn list.
    constexpr uint64_t crew[]={
        0x43AAF17438E2447Full,0x7D2042290C6283EFull,0x887D7A6490884A6Dull,
        0xE101F0C412D99452ull,0xE666670D0D0827CFull,0xF77B9AF8AFF2D484ull,
    };
    return std::binary_search(std::begin(crew),std::end(crew),key);
}

// Generic uniformed patrol and dispatch drivers from ViceHook 0.15.0
// menu/spawnlist.h. These can drive the same base models as civilians.
inline bool patrolOfficer(uint64_t key) {
    constexpr uint64_t officers[]={
        0x027E03FE868F7130ull,0x04A809E3AC04CBC5ull,0x0956BA27F24BBCB1ull,0x0BAF7D0D002F6FFEull,
        0x104FC936332E200Bull,0x14D45C85EF35F23Eull,0x16073856C0BAC7F1ull,0x19BB042A267E2A4Full,
        0x1A9F44711FCC6BCEull,0x1D37423FBF83F041ull,0x1DBEF8DDE258D670ull,0x201899B2A249F0FCull,
        0x21ADA89B44B3B02Cull,0x2521655E94E6119Full,0x291D791AC94A7815ull,0x2B13D818F3E5E50Dull,
        0x2E713F3A837DDE71ull,0x350EEC4E368CD615ull,0x36CB5213A45139F9ull,0x3B070EE77EACCE7Eull,
        0x3FE601453841B7C1ull,0x420981563ABB7F00ull,0x48FA43A3052A9F80ull,0x51E85DCDE2E476A1ull,
        0x59D92C7037B22B6Bull,0x5F3CE8B799B5FDBDull,0x6B3726AE056E0A24ull,0x72EAD83E260C5ACEull,
        0x8B7C3775D51AD4D4ull,0x905A787467808668ull,0x94158A5F6B0C450Aull,0x95B5EA049863CC93ull,
        0x98DE1B2A94C0E721ull,0x9A48388B0AD1E29Full,0x9FE46B49F4D9A5EAull,0xABF1E9208E7F21EAull,
        0xB626FC185E068812ull,0xBC5F27FD146C4DC7ull,0xC3710A826B814AD4ull,0xCD43F95909C75EBEull,
        0xCD6DE0990EEE91C2ull,0xD7514B926F90F07Dull,0xD76B8C486AFE330Full,0xD958FF6A147A4DFCull,
        0xE0D227A44387B3E9ull,0xE91A0B195DB4537Full,0xEAF0F93068C22048ull,0xED75019EC9F6E151ull,
        0xFB38739E1536B27Full,0xFCD7E3A6DE7A1CA3ull,
    };
    return std::binary_search(std::begin(officers),std::end(officers),key);
}

inline bool sharedPatrolModel(uint64_t key) {
    switch (key) {
        case 0x72373068D9E0599Eull: // stanier
        case 0xBF0A70C52349C98Full: // stanierg2
        case 0x4A107770FE63D53Aull: // buffalo
        case 0x006FB8715D528CAEull: // buffalo6
        case 0xA8F68CE7E46E0D83ull: // impaler5
        case 0x96CED66C211414EDull: // aleutian
        case 0x1226EFAFEE3CCE80ull: // granger
        case 0xEAA63C6E490A96D5ull: // granger3600lx
        case 0xAB8A9425D879B1C4ull: // montagne
        case 0xA50F1E0137DD851Full: // montagnexl
        case 0x81BDC927EE9C8D03ull: // bison
        case 0xF8725D4D916C3935ull: // montagnepu
        case 0xFDC2384703533C75ull: // rancher
            return true;
        default: return false;
    }
}

inline bool policeResponse(uint64_t key,bool siren,int wanted,bool uniform) {
    if (key==0x813B4B530E463889ull || key==0x0BB9FDEFC4BDE3DBull) return true; // Brigade, Riot
    return sharedPatrolModel(key) && (uniform || (siren && wanted>0));
}

}
