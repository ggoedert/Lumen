//==============================================================================================================================================================================
/// \file
/// \brief     client application interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once

#include "lApplication.h"
#include "lScene.h"

CLASS_PTR_DEF(AmbientTest);

/// AmbientTest class
class AmbientTest : public Lumen::Application
{
    CLASS_NO_DEFAULT_CTOR(AmbientTest);
    CLASS_NO_COPY_MOVE(AmbientTest);
    CLASS_PTR_MAKER(AmbientTest);

public:
    /// initialize ambienttest
    void Initialize(const Lumen::ApplicationWeakPtr &application) override;

    /// shutdown ambienttest
    void Shutdown() override;

    /// get winwdow size
    void GetWindowSize(int &width, int &height) override;

    /// TEMP DELME!
    void New() override;

    /// TEMP DELME!
    void Open() override;

private:
    /// constructor
    explicit AmbientTest(std::string_view name, const int version) : Lumen::Application() {}

    /// main scene
    Lumen::ScenePtr mMainScene;
};
