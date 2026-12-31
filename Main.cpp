#include <plugin.h> // Plugin-SDK version 1002 from 2025-12-09 23:18:09
#include "Settings.h"
#include "CCamera.h"
#include "CWorld.h"
#include "CWeaponInfo.h"
#include "CAnimBlendAssociation.h"
#include "CAnimManager.h"
#include "extensions/ScriptCommands.h"
#include "cDMAudio.h"

using namespace plugin;

struct Main
{
    const int MINSLOT = 0;
#ifdef GTAVC
    const int MAXSLOT = 9;
    const uint PEDSTATE_DRAGGED_FROM_CAR = 0x39U;
    const uint PEDSTATE_EXIT_THE_CAR = 0x3CU;
    uint CamHeight = 0x68ACAC;
    uint CamDist = 0x68AC9C;
#else
    const int MAXSLOT = 12;
    const uint PEDSTATE_DRAGGED_FROM_CAR = 0x33U;
    const uint PEDSTATE_EXIT_THE_CAR = 0x36U;
    uint CamHeight = 0x5F07EC;
    uint CamDist = 0x5F07DC;
#endif
    bool init = false;
    bool Driveby;
    bool CameraTakenOver = false; // NEW: tracks if we're holding camera in aim mode
    uchar HoldAim;
    int ShootDelay, Speed, SwitchDelay, WaitFrames;
    float CamOrigY, CamOrigZ;
    CAnimBlendAssociation* AimAnim;

    uint ShootDir1, ShootDir2, ShootDir3, ShootDir4, CamRes;
#ifdef GTAVC
    uint CrossRes1, CrossRes2;
#else
    uint ShootDir5;
    uchar CrossRes1, CrossRes2;
#endif

    Main()
    {
        settings.Read();
        // CHANGED: reset CameraTakenOver on script init too
        Events::initScriptsEvent += [] { gInstance.ResetVariables(); gInstance.CameraTakenOver = false; };
        Events::gameProcessEvent += [] { gInstance.ProcessDrivebyReload(); };
        Events::processScriptsEvent += []{ gInstance.OnGameProcess(); };
    }

    void ResetVariables()
    {
       
        // restore camera collision
#ifdef GTAVC
        patch::SetUInt(0x47C539, 0x90C840F, true);
        patch::SetUShort(0x47C53D, 0x0, true);
        patch::SetUInt(0x47CAC3, 0xFD87850F, true);
        patch::SetUShort(0x47CAC7, 0xFFFF, true);
#else
        patch::SetUChar(0x460A7B, 0x75, true);
        patch::SetUInt(0x4605F3, 0x07C7840F, true);
        patch::SetUShort(0x4605F7, 0x0, true);
#endif

        if (!init)
        {
            // These are supposed to store classic axis' default hooks in memory to restore later, hopefully nothing goes wrong (everything will definitely go wrong)
#ifdef GTAVC
            ShootDir1 = patch::GetUInt(0x52D73F, true);
            ShootDir2 = patch::GetUInt(0x5D18E8, true);
            ShootDir3 = patch::GetUInt(0x5CDA45, true);
            ShootDir4 = patch::GetUInt(0x5CCC15, true);
            CamRes = patch::GetUInt(0x483BA2, true);
            CrossRes1 = patch::GetUInt(0x5577F8, true);
            CrossRes2 = patch::GetUInt(0x557714, true);
#else
            ShootDir1 = patch::GetUInt(0x4E6563, true);
            ShootDir2 = patch::GetUInt(0x55D88C, true);
            ShootDir3 = patch::GetUInt(0x560C26, true);
            ShootDir4 = patch::GetUInt(0x561E64, true);
            ShootDir5 = patch::GetUInt(0x4EDAD2, true);
            CamRes = patch::GetUInt(0x459A7D, true);
            CrossRes1 = patch::GetUChar(0x505628, true);
            CrossRes2 = patch::GetUChar(0x50554D, true);
#endif
            // store initial camera offsets (just in case of some weird mod idk)
            CamOrigZ = patch::GetFloat(CamHeight, false);
            CamOrigY = patch::GetFloat(CamDist, false);
            init = true;
        }
        else
        {
            // restore classic axis camera tomfuckery
#ifdef GTAVC
            patch::SetUInt(0x52D73F, ShootDir1, true);
            patch::SetUInt(0x5D18E8, ShootDir2, true);
            patch::SetUInt(0x5CDA45, ShootDir3, true);
            patch::SetUInt(0x5CCC15, ShootDir4, true);
            patch::SetUInt(0x483BA2, CamRes, true);
            patch::SetUInt(0x5577F8, CrossRes1, true);
            patch::SetUInt(0x557714, CrossRes2, true);
#else
            patch::SetUInt(0x4E6563, ShootDir1, true);
            patch::SetUInt(0x55D88C, ShootDir2, true);
            patch::SetUInt(0x560C26, ShootDir3, true);
            patch::SetUInt(0x561E64, ShootDir4, true);
            patch::SetUInt(0x4EDAD2, ShootDir5, true);
            patch::SetUInt(0x459A7D, CamRes, true);
            patch::SetUChar(0x505628, CrossRes1, true);
            patch::SetUChar(0x50554D, CrossRes2, true);

            // restore crappy auto fire 1st person aiming check (why is this even in GTA 3?)
            if (Driveby) { patch::NopRestore(0x4F014A, true); }
#endif
            // restore camera offsets
            patch::SetFloat(CamHeight, CamOrigZ, false);
            patch::SetFloat(CamDist, CamOrigY, false);
        }
        ShootDelay = 0;
        Speed = 0;
        SwitchDelay = 0;
        HoldAim = 3;
        Driveby = false;
        AimAnim = nullptr;
    }

    void OnGameProcess()
    {
        if (WaitFrames > 0) { WaitFrames--; }

        CPlayerPed* Playa = FindPlayerPed();
        if (!Playa) { return; }
        CPad* PlayaPad = CPad::GetPad(0);

        // CHANGED: handle camera restoration properly when leaving vehicle
        if (Playa->m_pArrestingCop != nullptr || Playa->m_fHealth <= 0 || PlayaPad->DisablePlayerControls || !Playa->m_bInVehicle || Playa->m_ePedState == PEDSTATE_DRAGGED_FROM_CAR || Playa->m_ePedState == PEDSTATE_EXIT_THE_CAR)
        {
            if (Driveby) { ResetDriveby(false); } // full restore
            else if (CameraTakenOver)
            {
                // Player left the vehicle while camera was still held in aim mode
                TheCamera.RestoreWithJumpCut();
                TheCamera.SetCameraDirectlyBehindForFollowPed_CamOnAString();
                CameraTakenOver = false;
                ResetVariables();
            }
            return;
        }

        CWeapon* Wep = Playa->GetWeapon();
        CWeaponInfo* WepInfo = CWeaponInfo::GetWeaponInfo(Wep->m_eWeaponType);
#ifdef GTAVC
        int slot = WepInfo->m_WeaponSlot; // weapon slot is actually the weapon slot
#else
        int slot = Wep->m_eWeaponType; // weapon slot is actually the weapon type (there aren't any weapon slots)
#endif

        if (KeyPressed(settings.NextKey) && CTimer::m_snTimeInMilliseconds - SwitchDelay >= settings.KeyDelay)
        {
            if (Driveby) { ResetDriveby(false); if (settings.ToggleAim) { HoldAim = 2; } }
            WepSwitch(Playa, slot, 1);
        }
        if (KeyPressed(settings.PrevKey) && CTimer::m_snTimeInMilliseconds - SwitchDelay >= settings.KeyDelay)
        {
            if (Driveby) { ResetDriveby(false); if (settings.ToggleAim) { HoldAim = 2; } }
            WepSwitch(Playa, slot, -1);
        }

        if (Aiming() && WepInfo->m_eWeaponFire == WEAPON_FIRE_INSTANT_HIT && WaitFrames <= 0 && !BlacklistWep(Wep->m_eWeaponType) && !BlacklistVeh(FindPlayerVehicle()->m_nModelIndex) && !PlayaPad->GetExitVehicle())
        {
            // ok why the fuck do I have to do this for GTA 3 specifically? because it decides not to use the switched weapon for whatever reason
#ifdef GTA3
            Playa->m_nSelectedWepSlot = (eWeaponType)slot;
#endif
            DrivebyFunc(Playa, PlayaPad, WepInfo);
        }
        else
        {
            // CHANGED: keep camera at aim angle when RMB is released
            if (Driveby) { ResetDriveby(true); }
        }
    }

    // Driveby function! We sure love the second ammendment!
    // Did I forget to mention I hate porting shit over to other games?
    void DrivebyFunc(CPlayerPed* Playa, CPad* PlayaPad, CWeaponInfo* WepInfo)
    {
        if (!Driveby)
        {
#ifdef GTAVC
            // check for driveby boolean to allow driveby and disable driveby
            if (!CWorld::Players[0].m_bCanDoDriveBy) { return; }
            CWorld::Players[0].m_bCanDoDriveBy = false;
#endif

            // disable camera collision
#ifdef GTAVC
            patch::SetUInt(0x47C539, 0x00090DE9, true);
            patch::SetUShort(0x47C53D, 0x9000, true);
            patch::Nop(0x47CAC3, 6, true);
#else
            patch::SetUChar(0x460A7B, 0xEB, true);
            patch::SetUInt(0x4605F3, 0x0007C8E9, true);
            patch::SetUShort(0x4605F7, 0x9000, true);
#endif

            // camera distance and height offsets
            if (Command<Commands::IS_PLAYER_IN_FLYING_VEHICLE>(0))
            {
                patch::SetFloat(CamHeight, settings.FlyZ, false);
                patch::SetFloat(CamDist, settings.FlyY, false);
            }
            else
            {
                switch (FindPlayerVehicle()->m_nVehicleClass)
                {
                case VEHICLE_BIKE:
                    patch::SetFloat(CamHeight, settings.BikeZ, false);
                    patch::SetFloat(CamDist, settings.BikeY, false);
                    break;
                case VEHICLE_BOAT:
                    patch::SetFloat(CamHeight, settings.BoatZ, false);
                    patch::SetFloat(CamDist, settings.BoatY, false);
                    break;
                case VEHICLE_HELI:
                case VEHICLE_PLANE:
                    patch::SetFloat(CamHeight, settings.FlyZ, false);
                    patch::SetFloat(CamDist, settings.FlyY, false);
                    break;
                default:
                    patch::SetFloat(CamHeight, settings.DefaultZ, false);
                    patch::SetFloat(CamDist, settings.DefaultY, false);
                    break;
                }
            }

            if (settings.CamVehID.size() > 0 && settings.CamVehZ.size() > 0 && settings.CamVehY.size() > 0
                && settings.CamVehID.size() == settings.CamVehZ.size()
                && settings.CamVehID.size() == settings.CamVehY.size()
                && settings.CamVehZ.size() == settings.CamVehY.size())
            {
                for (int i = 0; i < settings.CamVehID.size(); i++)
                {
                    if (FindPlayerVehicle()->m_nModelIndex == settings.CamVehID[i])
                    {
                        patch::SetFloat(CamHeight, settings.CamVehZ[i]);
                        patch::SetFloat(CamDist, settings.CamVehY[i]);
                    }
                }
            }

            // classic axis camera tomfuckery to restore original game functions
#ifdef GTAVC
            patch::SetUInt(0x52D73F, 0xFFF4816D, true);
            patch::SetUInt(0x5D18E8, 0xFFEA3FC4, true);
            patch::SetUInt(0x5CDA45, 0xFFEA7E67, true);
            patch::SetUInt(0x5CCC15, 0xFFEA8C97, true);
            patch::SetUInt(0x483BA2, 0xFFFF82E9, true);
            patch::SetUInt(0x5577F8, 0x00020EA4, true);
            patch::SetUInt(0x557714, 0x00020F88, true);
#else
            patch::SetUInt(0x4E6563, 0xFFF70EF9, true);
            patch::SetUInt(0x55D88C, 0xFFEF9BD0, true);
            patch::SetUInt(0x560C26, 0xFFEF6836, true);
            patch::SetUInt(0x561E64, 0xFFEF55F8, true);
            patch::SetUInt(0x4EDAD2, 0xFFF6998A, true);
            patch::SetUInt(0x459A7D, 0x000064EF, true);
            patch::SetUChar(0x505628, 0xFF, true);
            patch::SetUChar(0x50554D, 0xFF, true);

            // remove crappy auto fire 1st person aiming check
            patch::Nop(0x4F014A, 2, true);
#endif

            // NEW: only take camera control if not already held (preserves aim angle between sessions)
            if (!CameraTakenOver)
            {
                // take over the camera and use the on foot one
                TheCamera.TakeControl(Playa, MODE_FOLLOW_PED, 2, 0);
                TheCamera.SetCameraDirectlyBehindForFollowPed_CamOnAString();
                CameraTakenOver = true;
            }

            // don't forget to set current weapon to show the weapon model! (this is the only way for custom weapons with PSDK it seems)
#ifdef GTAVC
            Playa->SetCurrentWeapon(WepInfo->m_WeaponSlot);
#else
            Playa->SetCurrentWeapon(Playa->GetWeapon()->m_eWeaponType);
#endif
            Driveby = true;
        }
#ifdef GTAVC
        Playa->RemoveInCarAnims(true);
        AimAnim = CAnimManager::BlendAnimation(Playa->m_pRwClump, WepInfo->m_nAnimToPlay, ANIM_COLT45_COLT45_FIRE, 8.0f);
#else
        Playa->RemoveInCarAnims();
        AimAnim = CAnimManager::BlendAnimation(Playa->m_pRwClump, ANIM_GROUP_MAN, WepInfo->m_nAnimToPlay, 8.0f);
#endif
        if (AimAnim)
        {
            // freeze player's animation at the frame when they point the gun
            if (AimAnim->m_fCurrentTime > 0.4f)
            {
                AimAnim->m_fCurrentTime = 0.4f;
                AimAnim->m_fSpeed = 0.0f;
            }
        }

        // shitty hack to make driveby possible
        if (!PlayaPad->GetWeapon() || PlayaPad->GetHandBrake()) { return; }
        float mult = 1.0f;
        if (settings.WepMultID.size() > 0 && settings.WepMultVal.size() > 0 && settings.WepMultID.size() == settings.WepMultVal.size())
        {
            for (int i = 0; i < settings.WepMultID.size(); i++)
            {
                if (Playa->GetWeapon()->m_eWeaponType == settings.WepMultID[i]) { mult = settings.WepMultVal[i]; }
            }
        }
        if (CTimer::m_snTimeInMilliseconds - ShootDelay > Speed)
        {
            // let's try to make the vehicle the ignored entity with this following one to make bullets phase through it
            CWorld::pIgnoreEntity = FindPlayerVehicle(); // this is my future self here.. HOLY SHIT IT WORKS

            Playa->m_ePedState = PEDSTATE_SNIPER_MODE;
            Speed = (WepInfo->m_fAnimLoopEnd - WepInfo->m_fAnimLoopStart) * 990.0f / settings.WepMult / mult;
            ShootDelay = CTimer::m_snTimeInMilliseconds;
        }

    }

    // CHANGED: added keepCamera parameter
    // keepCamera = false -> full restore (camera back to car, patches restored)
    // keepCamera = true  -> camera stays at aim angle, patches stay active
    void ResetDriveby(bool keepCamera = false)
    {
#ifdef GTAVC
        CWorld::Players[0].m_bCanDoDriveBy = true;
        if (FindPlayerVehicle())
        {
            FindPlayerPed()->AddInCarAnims(FindPlayerVehicle(), true);
        }
#endif

        // unfreeze animation and let it play out
        if (AimAnim)
        {
            AimAnim->m_fSpeed = 100.0f;
        }

        WaitFrames = 10; // I had to make it wait to avoid weird animation issues

        if (!keepCamera)
        {
            // Full restore: camera back to normal, patches restored
            TheCamera.RestoreWithJumpCut();
            TheCamera.SetCameraDirectlyBehindForFollowPed_CamOnAString();
            CameraTakenOver = false;
            ResetVariables();
        }
        else
        {
            // NEW: keep camera in aim mode, keep patches active
            // Just reset the flags so next aim session works properly
            ShootDelay = 0;
            Speed = 0;
            SwitchDelay = 0;
            Driveby = false;
            AimAnim = nullptr;
            // Note: we intentionally do NOT restore camera or patches here
            // Camera will be restored when player actually exits vehicle
        }
    }

    // ironically enough, the most normal thing out of all this tomfuckery is the weapon switch function
    void WepSwitch(CPlayerPed* Playa, int slot, int step)
    {
        while (true)
        {
            slot += step;
            if (slot > MAXSLOT || slot < MINSLOT)
            {
                if (step == 1) { slot = MINSLOT; }
                else { slot = MAXSLOT; }
            }
            CWeaponInfo* WepInfo = CWeaponInfo::GetWeaponInfo(Playa->m_aWeapons[slot].m_eWeaponType);
            if ((Playa->m_aWeapons[slot].m_nAmmoTotal > 0 && WepInfo->m_eWeaponFire == WEAPON_FIRE_INSTANT_HIT && !BlacklistWep(Playa->m_aWeapons[slot].m_eWeaponType)) || slot == MINSLOT)
            {
                Playa->SetCurrentWeapon(slot);
                SwitchDelay = CTimer::m_snTimeInMilliseconds;
                return;
            }
        }
    }

    // blacklist checker for weapons
    bool BlacklistWep(eWeaponType WepID)
    {
        if (settings.BlacklistWep.size() > 0)
        {
            for (int i = 0; i < settings.BlacklistWep.size(); i++)
            {
                if (WepID == settings.BlacklistWep[i]) { return true; }
            }
        }
        return false;
    }
    // same shite except for vehicles
    bool BlacklistVeh(uint VehID)
    {
        if (settings.BlacklistVeh.size() > 0)
        {
            for (int i = 0; i < settings.BlacklistVeh.size(); i++)
            {
                if (VehID == settings.BlacklistVeh[i]) { return true; }
            }
        }
        return false;
    }

    // aim key check
    bool Aiming()
    {
        if (settings.ToggleAim)
        {
            // I hate the fact I have to check the key like this instead of there being some ready to use check... oh well!
            if (KeyPressed(settings.AimKey))
            {
                switch (HoldAim)
                {
                    case 0:
                        HoldAim = 2;
                        break;
                    case 1:
                        HoldAim = 3;
                        break;
                }
            }
            else
            {
                switch (HoldAim)
                {
                    case 2:
                        HoldAim = 1;
                        break;
                    case 3:
                        HoldAim = 0;
                        break;
                }
            }
            if (HoldAim == 1 || HoldAim == 2) { return true; }
        }
        else
        {
            return KeyPressed(settings.AimKey);
        }
        return false;
    }

    // This code is meant to reload the weapon the player to avoid weird delays with weapon states or unresponsiveness
    void ProcessDrivebyReload()
    {
        if (!FindPlayerPed() || !settings.AutoReload) { return; }

        if (!FindPlayerPed()->m_bInVehicle) { return; }

        if (!Driveby)
        {
            // auto reload without using the weapon
            if (!CPad::GetPad(0)->GetWeapon() && !CPad::GetPad(0)->GetLookLeft() && !CPad::GetPad(0)->GetLookRight())
            {
                if (FindPlayerPed()->GetWeapon()->m_nAmmoInClip < CWeaponInfo::GetWeaponInfo(FindPlayerPed()->GetWeapon()->m_eWeaponType)->m_nAmountofAmmunition && FindPlayerPed()->GetWeapon()->m_nAmmoTotal > 0)
                {
                    FindPlayerPed()->GetWeapon()->Reload();
                    FindPlayerPed()->GetWeapon()->m_eWeaponState = WEAPONSTATE_READY;
                }
            }
        }
        else
        {
            if (FindPlayerPed()->GetWeapon()->m_nAmmoInClip < 1 && FindPlayerPed()->GetWeapon()->m_nAmmoTotal > 0)
            {
                FindPlayerPed()->GetWeapon()->Reload();
                FindPlayerPed()->GetWeapon()->m_eWeaponState = WEAPONSTATE_READY;
                // check fast reload first to see if we should play the sound or if we should shorten the delay
                if (!CWorld::Players[0].m_bFastReload)
                {
                    Speed = CWeaponInfo::GetWeaponInfo(FindPlayerPed()->GetWeapon()->m_eWeaponType)->m_nReload;
                    // play the damn audio to indicate the weapon reloaded (I totally didn't have to borrow from my reload mod for this)
#ifdef GTAVC
                    DMAudio.PlayOneShot(FindPlayerPed()->m_nAudioEntityId, 56, float(FindPlayerPed()->GetWeapon()->m_eWeaponType));
#else
                    DMAudio.PlayOneShot(FindPlayerPed()->m_nAudioEntityId, 48, 0.0);
#endif
                }
            }
        }
    }

} gInstance;
