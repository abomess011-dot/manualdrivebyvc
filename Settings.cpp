#include <plugin.h>
#include "Settings.h"

Settings settings;

void Settings::Read() {
    std::string ini = PLUGIN_FILENAME;
    ini.replace(ini.find_last_of("."), 4, ".ini");
    plugin::config_file cfg(ini);

    AimKey = cfg["AimKey"].asInt(2);
    ToggleAim = cfg["ToggleAim"].asBool(false);
    AutoReload = cfg["AutoReload"].asBool(true);
    PrevKey = cfg["Previous"].asInt(49);
    NextKey = cfg["Next"].asInt(50);
    KeyDelay = cfg["Delay"].asInt(150);
    BikeZ = cfg["BikeZ"].asFloat(1.0f);
    BikeY = cfg["BikeY"].asFloat(2.0f);
    BoatZ = cfg["BoatZ"].asFloat(1.5f);
    BoatY = cfg["BoatY"].asFloat(5.0f);
    FlyZ = cfg["FlyZ"].asFloat(1.5f);
    FlyY = cfg["FlyY"].asFloat(5.0f);
    DefaultZ = cfg["DefaultZ"].asFloat(1.5f);
    DefaultY = cfg["DefaultY"].asFloat(5.0f);
    WepMult = cfg["WepMult"].asFloat(1.0f);
    CamVehID = cfg["CamVehID"].asIntArray();
    CamVehZ = cfg["CamVehZ"].asFloatArray();
    CamVehY = cfg["CamVehY"].asFloatArray();
    BlacklistWep = cfg["BlacklistWep"].asIntArray();
    BlacklistVeh = cfg["BlacklistVeh"].asIntArray();
    WepMultID = cfg["WepMultID"].asIntArray();
    WepMultVal = cfg["WepMultVal"].asFloatArray();
}