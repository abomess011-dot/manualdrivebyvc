#include <plugin.h> // Plugin-SDK version 1002 from 2025-12-09 23:18:09
#include <cmath>
#include "Settings.h"
#include "CCamera.h"
#include "CWorld.h"
#include "CWeaponInfo.h"
#include "CAnimBlendAssociation.h"
#include "CAnimManager.h"
#include "extensions/ScriptCommands.h"
#include "cDMAudio.h"

using namespace plugin;

template <typename TCam>
float GetCamHoriz(TCam& cam) {
    if constexpr (requires { cam.HorizontalAngle; }) return cam.HorizontalAngle;
    else if constexpr (requires { cam.m_fHorizontalAngle; }) return cam.m_fHorizontalAngle;
    else return 0.0f;
}

template <typename TCam>
void SetCamHoriz(TCam& cam, float val) {
    if constexpr (requires { cam.HorizontalAngle; }) cam.HorizontalAngle = val;
    else if constexpr (requires { cam.m_fHorizontalAngle; }) cam.m_fHorizontalAngle = val;
}

template <typename TCam>
float GetCamVert(TCam& cam) {
    if constexpr (requires { cam.VerticalAngle; }) return cam.VerticalAngle;
    else if constexpr (requires { cam.m_fVerticalAngle; }) return cam.m_fVerticalAngle;
    else return 0.0f;
}

template <typename TCam>
void SetCamVert(TCam& cam, float val) {
    if constexpr (requires { cam.VerticalAngle; }) cam.VerticalAngle = val;
    else if constexpr (requires { cam.m_fVerticalAngle; }) cam.m_fVerticalAngle = val;
}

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
    bool Driveby = false;
    bool FreeCarCamActive = false;
    float SavedHoriz = 0.0f;
    float SavedVert = 0.0f;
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
        Events::initScriptsEvent += [this] { this->ResetVariables(); };
        Events::gameProcessEvent += [this] { this->ProcessDrivebyReload(); };
        Events::processScriptsEvent += [this] { this->OnGameProcess(); };
    }

    void ApplyVehicleCamOffsets(CVehicle* veh)
    {
        if (!veh) return;
        if (Command<Commands::IS_PLAYER_IN_FLYING_VEHICLE>(0))
        {
            patch::SetFloat(CamHeight, settings.FlyZ, false);
            patch::SetFloat(CamDist, settings.FlyY, false);
        }
        else
        {
            switch (veh->m_nVehicleClass)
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
                if (veh->m_nModelIndex == settings.CamVehID[i])
                {
                    patch::SetFloat(CamHeight, settings.CamVehZ[i]);
                    patch::SetFloat(CamDist, settings.CamVehY[i]);
                }
            }
        }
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
        FreeCarCamActive = false;
        AimAnim = nullptr;
    }

    void ExitVehicleCamCleanup()
    {
        if (FreeCarCamActive)
        {
            TheCamera.RestoreWithJumpCut();
            FreeCarCamActive = false;
        }
        if (Driveby)
        {
            ResetDriveby(true);
        }
        else
        {
            ResetVariables();
        }
    }

    void OnGameProcess()
    {
        if (WaitFrames > 0) { WaitFrames--; }

        CPlayerPed* Playa = FindPlayerPed();
        if (!Playa) { return; }
        CPad* PlayaPad = CPad::GetPad(0);

        if (Playa->m_pArrestingCop != nullptr || Playa->m_fHealth <= 0 || PlayaPad->DisablePlayerControls || !Playa->m_bInVehicle || Playa->m_ePedState == PEDSTATE_DRAGGED_FROM_CAR || Playa->m_ePedState == PEDSTATE_EXIT_THE_CAR)
        {
            if (Driveby || FreeCarCamActive) { ExitVehicleCamCleanup(); }
            return;
        }

        // تحديث زاوية الكاميرا الحرة داخل المركبة بشكل موحد في الوقوف والحركة
        if (FreeCarCamActive && !Driveby)
        {
            // السماح بالنظر لليمين/اليسار/الخلف بأزرار لوحة المفاتيح وإلغاء الثبات مؤقتاً عند استخدامها
            if (PlayaPad->GetLookLeft() || PlayaPad->GetLookRight())
            {
                TheCamera.RestoreWithJumpCut();
                FreeCarCamActive = false;
            }
            else
            {
                auto& cam = TheCamera.m_asCams[TheCamera.m_nActiveCam];
                // قراءة حركة الفأرة وتحديث الزاوية مباشرة حتى لا تسحبها اللعبة خلف السيارة أثناء الحركة
                float mouseX = CPad::NewMouseControllerState.x;
                float mouseY = CPad::NewMouseControllerState.y;

                if (std::abs(mouseX) > 0.01f || std::abs(mouseY) > 0.01f)
                {
                    SavedHoriz = GetCamHoriz(cam);
                    SavedVert = GetCamVert(cam);
                }
                else
                {
                    SetCamHoriz(cam, SavedHoriz);
                    SetCamVert(cam, SavedVert);
                }
            }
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
#ifdef GTA3
            Playa->m_nSelectedWepSlot = (eWeaponType)slot;
#endif
            DrivebyFunc(Playa, PlayaPad, WepInfo);
        }
        else
        {
            if (Driveby) { ResetDriveby(false); }
        }
    }

    void DrivebyFunc(CPlayerPed* Playa, CPad* PlayaPad, CWeaponInfo* WepInfo)
    {
#ifdef GTAVC
        // تفعيل مؤشر التصويب أثناء الضغط على RMB فقط
        patch::SetUInt(0x5577F8, 0x00020EA4, true);
        patch::SetUInt(0x557714, 0x00020F88, true);
#endif        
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

            ApplyVehicleCamOffsets(FindPlayerVehicle());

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

            // إذا كانت الكاميرا الحرة نشطة بالفعل، نحافظ على نفس زاويتها دون أي انزياح
            if (!FreeCarCamActive)
            {
                CVector lookDir = TheCamera.m_asCams[TheCamera.m_nActiveCam].m_vecFront;
                SavedHoriz = std::atan2(-lookDir.x, lookDir.y) - 1.5707963f;
                SavedVert = std::asin(std::fmax(-1.0f, std::fmin(1.0f, lookDir.z)));

                TheCamera.TakeControl(Playa, MODE_FOLLOW_PED, 2, 0);
                FreeCarCamActive = true;
            }

            auto& newCam = TheCamera.m_asCams[TheCamera.m_nActiveCam];
            SetCamHoriz(newCam, SavedHoriz);
            SetCamVert(newCam, SavedVert);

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

    void ResetDriveby(bool fullRestore = true)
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

        // حفظ زاوية التصويب الحالية لإبقاء الكاميرا في مكانها تماماً بعد ترك RMB
        auto& aimCam = TheCamera.m_asCams[TheCamera.m_nActiveCam];
        SavedHoriz = GetCamHoriz(aimCam);
        SavedVert = GetCamVert(aimCam);

        if (fullRestore)
        {
            TheCamera.RestoreWithJumpCut();
            FreeCarCamActive = false;
            ResetVariables();
        }
        else
        {
            // إبقاء الكاميرا في وضع المتابعة الحرة مع تثبيت الزاوية وإعادة ضبط حالة التصويب فقط
            bool keepFreeCam = FreeCarCamActive;
            float keepH = SavedHoriz;
            float keepV = SavedVert;

            ResetVariables();

            FreeCarCamActive = keepFreeCam;
            SavedHoriz = keepH;
            SavedVert = keepV;
            ApplyVehicleCamOffsets(FindPlayerVehicle());
             // إخفاء مؤشر التصويب وإعادة وضعية القيادة فور ترك RMB
            if (FindPlayerPed())
            {
                FindPlayerPed()->m_ePedState = (ePedState)0x32U; // PEDSTATE_DRIVING
            }
#ifdef GTAVC
            // تعطيل رسم مؤشر التصويب طالما زر التصويب غير مضغوط
            patch::SetUInt(0x5577F8, CrossRes1, true);
            patch::SetUInt(0x557714, CrossRes2, true);
#endif
        }

        WaitFrames = 10;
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
