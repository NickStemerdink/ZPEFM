// Exercise the shared input owner using raw mouse data without key callbacks.
// A weapon may be reported by the inventory before it is actually drawn.
{
    constexpr Hash huntingKnife=0x6B992EEE;
    waitHandler=[](DWORD delay) {
        assert(!delay && world.ms<6500);
        assert(!world.grants && !world.restores);
        world.ms+=20;
        drawing::reset();
        if (world.ms<2200) return;
        const auto key=[](DWORD k) { press(k); press(k,false); };
        const bool captured=world.blockedActions==0x3fff && world.mouseCaptured && world.firingBlocked && world.mouseBlocked && world.rightBlocked;
        const bool native=!world.blockedActions && !world.mouseCaptured && !world.firingBlocked && !world.mouseBlocked && !world.rightBlocked;
        const auto frame=(world.ms-2200)/20;
        switch (frame) {
        case 0:
            assert(native && !world.owned && !world.icon);
            key('1');
            break;
        case 1:
            assert(captured && world.draws==1 && !world.modeBlocked && !device.active);
            world.selected=world.carriedWeapon;
            world.armAllowed=false;
            break;
        case 2:
            assert(captured && !world.modeBlocked && !device.active);
            world.armAllowed=true;
            break;
        case 3:
            assert(captured && world.modeBlocked && world.draws==1);
            registeredKeys('1',1,0,FALSE,FALSE,TRUE,FALSE);
            break;
        case 4:
            assert(captured && world.cue!="MODE_UP");
            key('1');
            break;
        case 5:
            assert(captured && world.cue=="MODE_UP");
            key('1');
            break;
        case 6:
            assert(world.cue=="MODE_DOWN");
            key('2');
            break;
        case 7:
            assert(captured && device.active && world.clearBlocked);
            world.buttons=1;
            break;
        case 8:
            assert(device.pin.valid() && world.cue=="PIN");
            key('1');
            break;
        case 9:
            assert(device.active && device.pin.valid());
            world.wall=true;
            world.buttons=0;
            break;
        case 10:
            assert(device.active && device.net.links.empty());
            world.buttons=1;
            break;
        case 11:
            assert(captured && device.net.links.size()==1);
            world.buttons=0;
            world.wall=false;
            key('2');
            break;
        case 12:
            assert(native && !device.active && world.selected==world.carriedWeapon);
            key('1');
            break;
        case 13:
            assert(captured && world.modeBlocked && world.draws==1);
            world.buttons=2;
            break;
        case 14:
            assert(captured && held.id==body);
            world.buttons=3;
            break;
        case 15:
            assert(captured && held.id==body);
            world.buttons=2;
            break;
        case 16:
            assert(captured && !held.id.valid() && world.cue=="LAUNCH");
            world.buttons=0;
            break;
        case 17:
            press(VK_TAB);
            break;
        case 18:
            assert(native && world.title && world.tile);
            key('2');
            break;
        case 19:
            assert(native && world.madTitle);
            press(VK_TAB,false);
            world.selected=0x7115D13Au; // The launcher must always be a normal weapon.
            break;
        case 20:
            assert(native && !device.active && world.draws==1);
            world.inCar=true;
            key('2');
            break;
        case 21:
            assert(native);
            world.inCar=false;
            break;
        case 38:
            assert(native);
            key('2');
            break;
        case 39:
            assert(captured && !device.active && world.draws==2);
            world.selected=world.carriedWeapon;
            break;
        case 40:
            assert(captured && device.active);
            world.focus=false;
            key('1');
            break;
        case 41:
            assert(native && !device.active);
            world.focus=true;
            break;
        case 59:
            assert(captured && device.active && world.draws==2);
            world.scroll+=120;
            break;
        case 60:
            assert(native && !device.active);
            world.selected=pistol;
            break;
        case 61:
            assert(native && world.selected==pistol);
            world.selected=world.carriedWeapon;
            break;
        case 62:
            assert(captured && device.active);
            world.weaponKnown=false;
            break;
        case 63:
            assert(captured && !device.active);
            world.weaponKnown=true;
            break;
        case 64:
            assert(captured && device.active);
            world.mouseAvailable=false;
            break;
        case 65:
            assert(captured && device.active);
            world.mouseAvailable=true;
            world.selected=fists;
            break;
        case 66:
            assert(native && !device.active);
            key('2');
            break;
        case 67:
        case 150:
            assert(captured && !device.active && world.draws==3);
            break;
        case 157:
            assert(native && !device.active && world.draws==3);
            world.selected=pistol;
            break;
        case 158:
            assert(native && !device.active);
            world.armAllowed=false;
            key('1');
            break;
        case 159:
            assert(captured && world.draws==4 && !world.modeBlocked);
            world.selected=world.carriedWeapon;
            world.armAllowed=true;
            break;
        case 160:
            assert(captured && world.modeBlocked);
            world.buttons=1;
            break;
        case 161:
            assert(captured);
            press(VK_TAB);
            break;
        case 162:
            assert(captured && !world.modeBlocked);
            press(VK_TAB,false);
            break;
        case 163:
            assert(captured && !world.modeBlocked);
            world.buttons=0;
            break;
        case 164:
            assert(captured && world.modeBlocked && !held.id.valid());
            key('2');
            break;
        case 165:
            assert(captured && device.active);
            world.buttons=2;
            world.scroll+=120;
            break;
        case 166:
            assert(captured && !device.active);
            world.buttons=0;
            break;
        case 167:
            assert(native);
            key('2');
            break;
        case 168:
            assert(captured && device.active);
            world.armAllowed=false;
            world.buttons=1;
            break;
        case 169:
        case 170:
            assert(captured && !device.active);
            break;
        case 171:
            world.buttons=0;
            world.armAllowed=true;
            break;
        case 172:
            assert(captured && device.active);
            key('1');
            break;
        case 173:
            assert(captured && world.modeBlocked);
            key(VK_F4);
            break;
        case 174:
            assert(native && !world.modeBlocked);
            break;
        case 192:
            assert(captured && world.modeBlocked);
            world.frozenTime=world.ms-20;
            break;
        case 193:
            assert(captured && world.modeBlocked);
            world.frozenTime=0;
            press(VK_TAB);
            break;
        case 194:
            assert(native && world.tile);
            press(VK_LBUTTON);
            break;
        case 195:
            assert(captured);
            press(VK_TAB,false);
            break;
        case 196:
            assert(captured && !device.active && !device.pin.valid());
            press(VK_LBUTTON,false);
            break;
        case 197:
            assert(captured && device.active && !device.pin.valid());
            throw Done{};
        }
        world.blockedActions=0;
        world.tile=world.title=world.madTitle=false;
        world.mouseCaptured=world.modeBlocked=world.clearBlocked=world.firingBlocked=world.mouseBlocked=world.rightBlocked=false;
    };
    for (Hash carried : {huntingKnife,Hash{0xA17B7528u},bat}) {
        world={};
        world.selected=fists;
        world.carriedWeapon=carried;
        world.delayDraw=true;
        world.owned=world.icon=false;
        world.directTools=world.cablesEnabled=true;
        press(VK_RBUTTON,false);
        press(VK_LBUTTON,false);
        try { run(); } catch (const Done&) {}
        reloadHandler();
    }
    // Fill an empty native slot, restore fists, select the knuckles on
    // the wheel without shortcuts, then leave the weapon to use a pistol.
    waitHandler=[](DWORD delay) {
        assert(!delay && world.ms<3600);
        world.ms+=20;
        drawing::reset();
        if (world.ms>=2200) {
            switch ((world.ms-2200)/20) {
            case 0:
                assert(world.grants==1 && world.restores==1 && world.owned && world.selected==fists);
                press(VK_TAB);
                break;
            case 1:
                assert(world.tile && world.title && !world.mouseBlocked);
                world.selected=knuckles;
                press(VK_TAB,false);
                break;
            case 2:
                assert(world.modeBlocked && world.blockedActions==0x3fff && !world.draws);
                world.selected=pistol;
                break;
            case 3:
                assert(!world.modeBlocked && !world.mouseCaptured && !world.blockedActions);
                assert(world.selected==pistol && world.grants==1 && world.restores==1);
                throw Done{};
            }
        }
        world.blockedActions=0;
        world.mouseBlocked=world.mouseCaptured=world.modeBlocked=false;
    };
    world={};
    world.cablesEnabled=true;
    world.selected=fists;
    world.icon=world.owned=false;
    try { run(); } catch (const Done&) {}
    reloadHandler();

    // At spawn the first shortcut can precede the inventory update. A
    // rejected grant must not repurpose the player's launcher instead.
    waitHandler=[](DWORD delay) {
        assert(!delay && world.ms<3000);
        world.ms+=20;
        drawing::reset();
        if (world.ms==640) {
            press('2');
            press('2',false);
        }
        if (world.ms==2600) {
            assert(world.grants==1 && !world.restores && !world.draws);
            if (world.grantFails) {
                assert(!device.active && !world.mouseCaptured && !world.blockedActions);
                assert(world.selected==0x7115D13Au);
            } else {
                assert(device.active && world.selected==knuckles);
                assert(world.mouseCaptured && world.blockedActions==0x3fff);
            }
            throw Done{};
        }
    };
    for (bool denied : {false,true}) {
        world={};
        world.cablesEnabled=true;
        world.selected=world.carriedWeapon=0x7115D13Au;
        world.icon=world.owned=false;
        world.grantFails=denied;
        try { run(); } catch (const Done&) {}
        reloadHandler();
    }
    std::puts("Melee wheel selection, empty slot, knives, input masks, failed draws and control recovery passed");
}
