#ifndef AUTO_SERIAL_TESTS_ACTOR_H_
#define AUTO_SERIAL_TESTS_ACTOR_H_

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "auto_serial/marker.h"

// std::unique_ptr<基底> で派生クラスを持つ型。派生クラスは monster.h にある。
namespace actors
{

struct Actor
{
	AUTO_SERIAL_CLASS(Actor)
	Actor() = default;
	virtual ~Actor() = default;

	std::string name;
	// 自分と同じ基底を指す。
	std::vector<std::unique_ptr<Actor>> children;
};

// 抽象クラス。
class Weapon
{
	AUTO_SERIAL_CLASS(Weapon)
public:
	Weapon() = default;
	virtual ~Weapon() = default;
	virtual int Damage() const = 0;

	int level = 1;
};

// 派生クラスのない、仮想関数のある型。
struct Camera
{
	AUTO_SERIAL_CLASS(Camera)
	Camera() = default;
	virtual ~Camera() = default;

	float zoom = 1.0f;
};

// 仮想関数のない型。
struct Point
{
	AUTO_SERIAL_CLASS(Point)
	Point() = default;

	int x = 0;
	std::unique_ptr<Point> next;
};

struct World
{
	AUTO_SERIAL_CLASS(World)
	World() = default;

	std::vector<std::unique_ptr<Actor>> actors;
	std::map<std::string, std::unique_ptr<Weapon>> weapons;
	std::unique_ptr<Camera> camera;
	std::unique_ptr<Point> path;
	std::unique_ptr<int> number;
};

}  // namespace actors

#endif  // AUTO_SERIAL_TESTS_ACTOR_H_
