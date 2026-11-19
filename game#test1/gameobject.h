#pragma once
#include <glm/glm.hpp>
#include "Animation.h"
#include <vector>

enum class PlayerState {
	IDLE,
	running,
	JUMPING
	
};

enum class BulletState {
	moving, coliding, inactive
};

enum class EnemyState {
	shambling, damaged, dead
};

struct playerData
{
	PlayerState state;
	Timer weaponTimer;
	
	playerData() :weaponTimer(0.15f)
	{
		state = PlayerState::IDLE;
		
	}
};

struct LevelData
{
	
};

struct EnemyData
{
	EnemyState state;
	Timer damagedTimer;
	Timer respawnTimer;
	glm::vec2 spawnPosition;
	int healthPoints;
	EnemyData() : state(EnemyState::shambling), damagedTimer(0.5f), respawnTimer(2.0f), spawnPosition(0,0)
	{
		healthPoints = 100;
	}
};

struct bulletData
{
	BulletState state;
	bulletData() : state(BulletState::moving) 
	{}
};
union objectData
{
	playerData player;
	LevelData level;
	EnemyData enemy;
	bulletData bullet;
};

enum class ObjectType
{
	player, level, enemy, bullet
};

struct GameObject
{
	ObjectType type;
	objectData data;
	glm::vec2 position, velocity, acceleration;
	float direction;
	float maxSpeedX;
	std::vector<Animation> animations;
	int currenAnimation;
	SDL_Texture* texture;
	bool dynamic;
	SDL_FRect collider;
	bool grounded;
	Timer flashTimer;
	bool shouldFlash;
	int spriteFrame;

	GameObject() : data{.level = LevelData()} ,collider{0}, flashTimer(0.05f)
	{
		type = ObjectType::level;
		maxSpeedX = 0.0f;
		direction = 1;
		position = velocity = acceleration = glm::vec2(0);
		currenAnimation = -1;
		texture = nullptr;
		dynamic = false;
		grounded = false;
		shouldFlash = false;
		spriteFrame = 1;
	}
};