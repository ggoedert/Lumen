//==============================================================================================================================================================================
/// \file
/// \brief     Editor Content interface
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#pragma once
#ifdef EDITOR

#include "lDefs.h"
#include "lEditor.h"

/// Lumen namespace
namespace Lumen
{
    CLASS_PTR_DEF(EditorContent);
    CLASS_PTR_DEF(EditorSelection);

    /// EditorContent class
    class EditorContent
    {
        CLASS_NO_DEFAULT_CTOR(EditorContent);
        CLASS_NO_COPY_MOVE(EditorContent);

    public:
        /// destructor
        ~EditorContent();

        /// creates a smart pointer version of the editor content, the asset that is clicked becomes the selection of the editor
        static EditorContentPtr MakePtr(const EditorSelectionPtr &selection);

        /// shutdown editor content
        void Shutdown();

        /// editor content dialog name
        static const char *Name();

        /// type of the drag and drop payload of an asset dragged from the panel, the payload is the path of the asset, with its end
        static const char *AssetPayload();

        /// process asset changes
        void ProcessAssetChanges(std::vector<AssetManager::AssetChange> &&assetBatch);

        /// run editor content
        void Run();

        /// return editor content window visibility
        bool Visible();

        /// set editor content window visibility
        void Show(bool visible);

    protected:
        /// constructs editor content
        explicit EditorContent(const EditorSelectionPtr &selection);

    private:
        /// private implementation
        CLASS_PIMPL_DEF(Impl);
    };
}
#endif
