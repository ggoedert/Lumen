//==============================================================================================================================================================================
/// \file
/// \brief     client application interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lApplication.h"
#include "lScene.h"

CLASS_PTR_DEF(BallGame);

/// BallGame class
class BallGame : public Lumen::Application
{
    CLASS_NO_DEFAULT_CTOR(BallGame);
    CLASS_NO_COPY_MOVE(BallGame);
    CLASS_PTR_MAKER(BallGame);

public:
    /// initialize ballgame
    void Initialize(const Lumen::ApplicationWeakPtr &application) override;

    /// shutdown ballgame
    void Shutdown() override;

    /// get winwdow size
    void GetWindowSize(int &width, int &height) override;

    /// TEMP DELME!
    void New() override;

    /// TEMP DELME!
    void Open() override;

private:
    /// constructor
    explicit BallGame(std::string_view name, const int version) : Lumen::Application() {}

    /// main scene
    Lumen::ScenePtr mMainScene;
};
