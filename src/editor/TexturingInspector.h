//
//  TexturingInspector.h
//  Cucumber
//

#pragma once

#include "editing/FaceTexturing.h"

class EditorManager;
class LevelEditSession;

class TexturingInspector
{
public:
    void draw(LevelEditSession& session, EditorManager& manager);

private:
    glm::vec2 m_repeat{1.0f, 1.0f};
    float m_nudgeStep = 0.0f;
};
