//==============================================================================================================================================================================
/// \file
/// \brief     Editor interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once
#ifdef EDITOR

#include "lAssetManager.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(Editor);
    CLASS_PTR_DEF(EditorSelection);
    CLASS_PTR_DEF(EditorScene);
    CLASS_WEAK_PTR_DEF(Application);

    /// Editor class
    class Editor : public std::enable_shared_from_this<Editor>
    {
        CLASS_NO_DEFAULT_CTOR(Editor);
        CLASS_NO_COPY_MOVE(Editor);

    public:
        /// virtual destructor
        virtual ~Editor();

        /// creates a smart pointer version of the editor
        static EditorPtr MakePtr(const ApplicationWeakPtr &application);

        /// initialize editor
        virtual void Initialize();

        /// shutdown editor
        virtual void Shutdown();

        /// editor first run
        virtual void FirstRun();

        /// process asset changes
        void ProcessAssetChanges(std::vector<AssetManager::AssetChange> &&assetBatch);

        /// run editor
        void Run();

        /// get the selection of the editor, the object that is selected and the callbacks of its changes
        [[nodiscard]] EditorSelectionPtr GetSelection() const;

        /// number of Scene panels, the editor makes them all at start, a closed one is hidden
        [[nodiscard]] size_t GetScenePanelCount() const;

        /// get a Scene panel by its index, the first is named Scene and the others by their number, nothing past the last
        [[nodiscard]] EditorScenePtr GetScenePanel(size_t index) const;

    private:
        /// constructs editor
        explicit Editor(const ApplicationWeakPtr &application);

        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
#endif
