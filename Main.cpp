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
    uchar HoldAim;
    int ShootDelay, Speed, SwitchDelay, WaitFrames;
    float CamOrigY, CamOrigZ;

    // === حالة الكاميرا الحرة ===
    bool  FreeCamActive = false;      // هل الكاميرا تحت تحكمنا الكامل
    float FreeCamAlpha = 0.0f;        // الزاوية الأفقية الحالية
    float FreeCamBeta  = 0.0f;        // الزاوية الرأسية الحالية
    float MouseSensitivity = 0.005f;  // حساسية الماوس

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
        Events::initScriptsEvent += [this] { this->ResetVariables(); };
        Events::gameProcessEvent += [this] { this->ProcessDrivebyReload(); };
        Events::processScriptsEvent += [this] { this->OnGameProcess(); };
    }

    void ResetVariables()
    {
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
            CamOrigZ = patch::GetFloat(CamHeight, false);
            CamOrigY = patch::GetFloat(CamDist, false);
            init = true;
        }
        else
        {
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

            if (Driveby) { patch::NopRestore(0x4F014A, true); }
#endif
            patch::SetFloat(CamHeight, CamOrigZ, false);
            patch::SetFloat(CamDist, CamOrigY, false);
        }
        ShootDelay = 0;
        Speed = 0;
        SwitchDelay = 0;
        HoldAim = 3;
        Driveby = false;
        AimAnim = nullptr;
        FreeCamActive = false;
    }

    void OnGameProcess()
    {
        if (WaitFrames > 0) { WaitFrames--; }

        CPlayerPed* Playa = FindPlayerPed();
        if (!Playa) { return; }
        CPad* PlayaPad = CPad::GetPad(0);

        // === إذا كنا في وضع الكاميرا الحرة (تحكم كامل) ===
        if (FreeCamActive)
        {
            if (!Playa->m_bInVehicle || Playa->m_pArrestingCop != nullptr || Playa->m_fHealth <= 0 || PlayaPad->DisablePlayerControls || Playa->m_ePedState == PEDSTATE_DRAGGED_FROM_CAR || Playa->m_ePedState == PEDSTATE_EXIT_THE_CAR)
            {
                // خرج من المركبة أو حالة غير صالحة — أنهِ الكاميرا الحرة
                FreeCamActive = false;
                if (Driveby) { ResetDriveby(); }
                TheCamera.Restore();
                return;
            }

            // اقرأ إدخال الماوس وحرّك الكاميرا
            float mouseX = PlayaPad->NewMouseControllerState.X;
            float mouseY = PlayaPad->NewMouseControllerState.Y;
            FreeCamAlpha += mouseX * MouseSensitivity;
            FreeCamBeta  += mouseY * MouseSensitivity;

            // حدّد المدى الرأسي
            if (FreeCamBeta >  1.5f) FreeCamBeta =  1.5f;
            if (FreeCamBeta < -1.5f) FreeCamBeta = -1.5f;

            // طبّق الزاوية على الكاميرا النشطة
            TheCamera.m_asCams[TheCamera.m_nActiveCam].m_fHorizontalAngle = FreeCamAlpha;
            TheCamera.m_asCams[TheCamera.m_nActiveCam].m_fVerticalAngle  = FreeCamBeta;

            // إذا ضغط RMB، ابدأ التصويب (DrivebyFunc سيتولى الأمر)
            if (Aiming())
            {
                // لا ننهي FreeCamActive هنا — DrivebyFunc سيستدعي TakeControl
                // لكننا نحتاج إلى حفظ الزاوية الحالية لبدء التصويب منها
                // DrivebyFunc سيقرأ Alpha/Beta الحالية
            }
        }

        // === الفحوصات الأساسية ===
        if (Playa->m_pArrestingCop != nullptr || Playa->m_fHealth <= 0 || PlayaPad->DisablePlayerControls || !Playa->m_bInVehicle || Playa->m_ePedState == PEDSTATE_DRAGGED_FROM_CAR || Playa->m_ePedState == PEDSTATE_EXIT_THE_CAR)
        {
            if (Driveby) { ResetDriveby(); }
            if (FreeCamActive)
            {
                FreeCamActive = false;
                TheCamera.Restore();
            }
            return;
        }

        CWeapon* Wep = Playa->GetWeapon();
        CWeaponInfo* WepInfo = CWeaponInfo::GetWeaponInfo(Wep->m_eWeaponType);
#ifdef GTAVC
        int slot = WepInfo->m_WeaponSlot;
#else
        int slot = Wep->m_eWeaponType;
#endif

        if (KeyPressed(settings.NextKey) && CTimer::m_snTimeInMilliseconds - SwitchDelay >= settings.KeyDelay)
        {
            if (Driveby) { ResetDriveby(); if (settings.ToggleAim) { HoldAim = 2; } }
            WepSwitch(Playa, slot, 1);
        }
        if (KeyPressed(settings.PrevKey) && CTimer::m_snTimeInMilliseconds - SwitchDelay >= settings.KeyDelay)
        {
            if (Driveby) { ResetDriveby(); if (settings.ToggleAim) { HoldAim = 2; } }
            WepSwitch(Playa, slot, -1);
        }

        if (Aiming() && WepInfo->m_eWeaponFire == WEAPON_FIRE_INSTANT_HIT && WaitFrames <= 0 && !BlacklistWep(Wep->m_eWeaponType) && !BlacklistVeh(FindPlayerVehicle()->m_nModelIndex) && !PlayaPad->GetExitVehicle())
        {
#ifdef GTA3
            Playa->m_nSelectedWepSlot = (eWeaponType)slot;
#endif
            DrivebyFunc(Playa, PlayaPad, WepInfo);
        }
        else
        {
            if (Driveby) { ResetDriveby(); }
        }
    }

    void DrivebyFunc(CPlayerPed* Playa, CPad* PlayaPad, CWeaponInfo* WepInfo)
    {
        if (!Driveby)
        {
#ifdef GTAVC
            if (!CWorld::Players[0].m_bCanDoDriveBy) { return; }
            CWorld::Players[0].m_bCanDoDriveBy = false;
#endif

#ifdef GTAVC
            patch::SetUInt(0x47C539, 0x00090DE9, true);
            patch::SetUShort(0x47C53D, 0x9000, true);
            patch::Nop(0x47CAC3, 6, true);
#else
            patch::SetUChar(0x460A7B, 0xEB, true);
            patch::SetUInt(0x4605F3, 0x0007C8E9, true);
            patch::SetUShort(0x4605F7, 0x9000, true);
#endif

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

            patch::Nop(0x4F014A, 2, true);
#endif

            // اقرأ الزاوية الحالية للكاميرا (التي قد تكون تحت سيطرة اللعبة أو FreeCam)
            float currentAlpha = TheCamera.m_asCams[TheCamera.m_nActiveCam].m_fHorizontalAngle;
            if (!GetModuleHandleA("LCSCarCam.asi"))
            {
                currentAlpha += 3.14159265f;
            }
            float currentBeta = TheCamera.m_asCams[TheCamera.m_nActiveCam].m_fVerticalAngle;

            // استخدم MODE_FIXED بدل MODE_FOLLOW_PED للحفاظ على الزاوية
            TheCamera.TakeControl(Playa, MODE_FIXED, 2, 0);

            // طبّق الزاوية المحفوظة
            TheCamera.m_asCams[TheCamera.m_nActiveCam].m_fHorizontalAngle = currentAlpha;
            TheCamera.m_asCams[TheCamera.m_nActiveCam].m_fVerticalAngle = currentBeta;

            // حفظ الزاوية في FreeCam للاستخدام لاحقاً
            FreeCamAlpha = currentAlpha;
            FreeCamBeta  = currentBeta;
            FreeCamActive = true;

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
            if (AimAnim->m_fCurrentTime > 0.4f)
            {
                AimAnim->m_fCurrentTime = 0.4f;
                AimAnim->m_fSpeed = 0.0f;
            }
        }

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
            CWorld::pIgnoreEntity = FindPlayerVehicle();

            Playa->m_ePedState = PEDSTATE_SNIPER_MODE;
            Speed = (WepInfo->m_fAnimLoopEnd - WepInfo->m_fAnimLoopStart) * 990.0f / settings.WepMult / mult;
            ShootDelay = CTimer::m_snTimeInMilliseconds;
        }
    }

    void ResetDriveby()
    {
#ifdef GTAVC
        CWorld::Players[0].m_bCanDoDriveBy = true;
        if (FindPlayerVehicle())
        {
            FindPlayerPed()->AddInCarAnims(FindPlayerVehicle(), true);
        }
#endif

        if (AimAnim)
        {
            AimAnim->m_fSpeed = 100.0f;
        }

        // حفظ الزاوية الحالية في FreeCam
        FreeCamAlpha = TheCamera.m_asCams[TheCamera.m_nActiveCam].m_fHorizontalAngle;
        FreeCamBeta  = TheCamera.m_asCams[TheCamera.m_nActiveCam].m_fVerticalAngle;

        // لا نستدعي Restore() — نستمر في TakeControl(MODE_FIXED)
        // الكاميرا تبقى في مكانها، واللاعب يمكنه تحريكها بالماوس
        // FreeCamActive يبقى true

        WaitFrames = 2;
        ResetVariables();
        FreeCamActive = true; // ResetVariables أعاد تعيينه إلى false
    }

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
                if (FreeCamActive)
                {
                    FreeCamActive = false;
                    TheCamera.Restore();
                }
                return;
            }
        }
    }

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

    bool Aiming()
    {
        if (settings.ToggleAim)
        {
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

    void ProcessDrivebyReload()
    {
        if (!FindPlayerPed() || !settings.AutoReload) { return; }

        if (!FindPlayerPed()->m_bInVehicle) { return; }

        if (!Driveby)
        {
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
                if (!CWorld::Players[0].m_bFastReload)
                {
                    Speed = CWeaponInfo::GetWeaponInfo(FindPlayerPed()->GetWeapon()->m_eWeaponType)->m_nReload;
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
