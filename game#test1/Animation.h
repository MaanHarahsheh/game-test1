#pragma once
#include "Timer.h"

class Animation
{
	Timer Timer;
	int framCount;

public:
	Animation() : Timer(0), framCount(0){}
	Animation(int framCount, float length) : framCount(framCount), Timer(length) {}
	
	float getLength() const { return Timer.getLength(); }

	int curentFrame() const
	{
		return static_cast<int>(Timer.getTime() / Timer.getLength() * framCount);
	}

	void step(float deltaTime)
	{
		Timer.step(deltaTime);
	
	}
	bool isDonne() const { return Timer.isTimeout(); }
};