#pragma once

class Settings {
public:
	bool ToggleAim, AutoReload;
	int AimKey, PrevKey, NextKey, KeyDelay;
	float DefaultY, DefaultZ, BikeY, BikeZ, BoatY, BoatZ, FlyY, FlyZ, WepMult;
	std::vector<int, std::allocator<int>>CamVehID, BlacklistWep, BlacklistVeh, WepMultID;
	std::vector<float, std::allocator<float>>CamVehZ, CamVehY, WepMultVal;

public:
	void Read();
};

extern Settings settings;