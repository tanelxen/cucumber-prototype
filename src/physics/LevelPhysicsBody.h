//
//  LevelPhysicsBody.h
//  Cucumber
//
//  Статическое физическое тело уровня в Jolt: составная форма из выпуклых оболочек солидов.
//

#pragma once

#include "PhysicsCommon.h"

#include <Jolt/Physics/Body/BodyID.h>

#include "level/LevelDocument.h"

class Entity;
class Component;

class LevelPhysicsBody
{
public:
    LevelPhysicsBody() = default;
    ~LevelPhysicsBody() { destroy(); }

    // Адрес m_userData отдаётся в Jolt, поэтому объект нельзя ни копировать, ни переносить
    LevelPhysicsBody(const LevelPhysicsBody&) = delete;
    LevelPhysicsBody& operator=(const LevelPhysicsBody&) = delete;

    // Пересоздаёт тело по документу. Пустой уровень: тела нет, результат true.
    // owner и component попадают в PhysicsUserData (для попаданий лучей и контактов).
    bool rebuild(const LevelDocument& level, Entity* owner, Component* component);

    void destroy();

    bool exists() const { return !m_bodyID.IsInvalid(); }

private:
    JPH::BodyID m_bodyID;
    PhysicsUserData m_userData;
};
