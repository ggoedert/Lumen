//==============================================================================================================================================================================
/// \file
/// \brief     Editor Content
/// \copyright Copyright (c) Gustavo Goedert. All rights reserved.
//==============================================================================================================================================================================
#ifdef EDITOR

#include "lEditorContent.h"
#include "lEditorSelection.h"
#include "lAssetManager.h"
#include "lImGuiLib.h"
#include "lNodeForest.h"

/// \cond
#include <filesystem>
/// \endcond

using namespace Lumen;

/// EditorContent::Impl class
class EditorContent::Impl
{
    CLASS_NO_DEFAULT_CTOR(Impl);
    CLASS_NO_COPY_MOVE(Impl);
    CLASS_PTR_UNIQUEMAKER(Impl);

public:
    /// asset tree node
    struct AssetTreeNode
    {
        std::string mFilename;
        bool mIsFolder;

        /// keys of the child nodes by file name
        std::unordered_map<std::string, size_t> mChildren = {};
    };

    /// asset tree
    using AssetTree = NodeForest<AssetTreeNode>;

    /// asset struct
    struct Asset
    {
        const char *mIcon;
        std::string mName;

        /// path of the asset, what the selection of the editor knows it by
        std::string mPath;
    };

    /// constructs editor
    explicit Impl(const EditorSelectionPtr &selection) : mSelection(selection), mWindowOpen(true)
    {
        mVisibleKey = AssetTree::NoKey;
        mAssetTree.insert(AssetTree::NoKey, AssetTreeNode { ".", true });
    }

    /// destructor
    ~Impl() = default;

    /// shutdown editor content
    void Shutdown()
    {
        // nothing in here may outlive the engine
        mVisibleAssets.clear();
        mVisibleDirty = true;
    }

    /// editor content dialog name
    static const char *Name()
    {
        return sName;
    }

    /// type of the drag and drop payload of an asset
    static const char *AssetPayload()
    {
        return sAssetPayload;
    }

    /// draw editor content
    void Draw()
    {
        DrawTree();
        ImGui::SameLine();
        DrawAssetBrowser();
    }

    /// draw tree
    void DrawTree()
    {
        // draw tree
        if (ImGui::BeginChild("##tree", ImVec2(300, 0), ImGuiChildFlags_ResizeX | ImGuiChildFlags_Borders | ImGuiChildFlags_NavFlattened))
        {
            ImGui::SetNextItemWidth(-FLT_MIN);
            ImGui::PushItemFlag(ImGuiItemFlags_NoNavDefaultFocus, true);
            ImGui::PopItemFlag();

            if (ImGui::BeginTable("##bg", 1, ImGuiTableFlags_RowBg))
            {
                auto nodeIt = mAssetTree.find(mAssetTree.roots().front());
                if (nodeIt != mAssetTree.end())
                {
                    for (AssetTree::KeyType &childKey : nodeIt->second.mChildKeys)
                    {
                        DrawTree(childKey);
                    }
                }
                ImGui::EndTable();
            }
        }
        ImGui::EndChild();
    }

    /// draw tree node
    void DrawTree(AssetTree::KeyType key)
    {
        auto nodeIt = mAssetTree.find(key);
        if (nodeIt != mAssetTree.end() && nodeIt->second.mData.mIsFolder)
        {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::PushID(static_cast<int>(key));
            ImGuiTreeNodeFlags tree_flags = ImGuiTreeNodeFlags_None;
            tree_flags |= ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick; // Standard opening mode as we are likely to want to add selection afterwards
            tree_flags |= ImGuiTreeNodeFlags_NavLeftJumpsToParent;  // Left arrow support
            tree_flags |= ImGuiTreeNodeFlags_SpanFullWidth;         // Span full width for easier mouse reach
            tree_flags |= ImGuiTreeNodeFlags_DrawLinesToNodes;      // Always draw hierarchy outlines
            if (key == mVisibleKey)
            {
                tree_flags |= ImGuiTreeNodeFlags_Selected;
            }
            if (nodeIt->second.mParentKey == AssetTree::NoKey)
            {
                ImGui::SetNextItemOpen(true, ImGuiCond_Once);
            }

            // we should not use the name as ID because they are not unique, so we use the UID as ID and display the name only in the label
            bool node_open = ImGui::TreeNodeEx("", tree_flags, "%s", nodeIt->second.mData.mFilename.c_str());
            if (ImGui::IsItemFocused() && mVisibleKey != key)
            {
                mVisibleKey = key;
                mVisibleDirty = true;
            }
            if (node_open)
            {
                for (AssetTree::KeyType &childKey : nodeIt->second.mChildKeys)
                {
                    DrawTree(childKey);
                }
                ImGui::TreePop();
            }
            ImGui::PopID();
        }
    }

    /// rebuild the list of assets of the visible folder, only needed when the visible folder or the asset tree changed
    void RebuildVisibleAssets()
    {
        // gather assets to display
        mVisibleAssets.clear();
        auto visibleNodeIt = mAssetTree.find(mVisibleKey);
        if (visibleNodeIt != mAssetTree.end())
        {
            for (AssetTree::KeyType &childKey : visibleNodeIt->second.mChildKeys)
            {
                auto childIt = mAssetTree.find(childKey);
                if (childIt != mAssetTree.end())
                {
                    AssetTree::Node &child = childIt->second;
                    auto parentIt = child.mParentKey;
                    std::string path = child.mData.mFilename;
                    while (parentIt != AssetTree::NoKey)
                    {
                        auto parentNodeIt = mAssetTree.find(parentIt);
                        if (parentNodeIt == mAssetTree.end())
                        {
                            break;
                        }
                        path = parentNodeIt->second.mData.mFilename + "/" + path;
                        parentIt = parentNodeIt->second.mParentKey;
                    }
                    if (path.starts_with("./"))
                    {
                        path = path.substr(2);
                    }

                    // make sure the visible asset has an asset info (created on first sight in the editor)
                    auto assetInfoExpected = AssetManager::GetAssetInfo(path);
                    if (!assetInfoExpected.HasValue())
                    {
                        DebugLog::Error("Unable to acquire asset info for file: {}, error: {}", path, assetInfoExpected.Error());
                        continue;
                    }

                    // a file is an asset when its extension has an asset type (AssetManager::RegisterType), any other file is shown as a plain file
                    if (child.mData.mIsFolder)
                    {
                        mVisibleAssets.push_back({ MATERIAL_ICONS_FOLDER, child.mData.mFilename, path });
                    }
                    else if (AssetManager::IsPackage(path))
                    {
                        // a package, the Inspector lists the assets it holds when it is selected
                        mVisibleAssets.push_back({ MATERIAL_ICONS_ASSET, child.mData.mFilename, path });
                    }
                    else if (AssetManager::GetAssetType(path) != HASH_INVALID)
                    {
                        mVisibleAssets.push_back({ MATERIAL_ICONS_ASSET, child.mData.mFilename, path });
                    }
                    else
                    {
                        mVisibleAssets.push_back({ MATERIAL_ICONS_FILE, child.mData.mFilename, path });
                    }
                }
            }
        }

        // sort assets alphabetically by name
        std::sort(mVisibleAssets.begin(), mVisibleAssets.end(), [](const Asset &a, const Asset &b) { return a.mName < b.mName; });
        mVisibleDirty = false;
    }

    /// draw asset browser
    void DrawAssetBrowser()
    {
        // the list is rebuilt when the visible folder or the tree changed, not on every frame
        if (mVisibleDirty)
        {
            RebuildVisibleAssets();
        }

        // draw assets in a grid, the selected one is the asset the selection of the editor has
        int drag_selected = -1;
        static bool drag_selecting = false;
        static ImVec2 drag_start;

        ImGui::BeginChild("AssetPanel", ImVec2(0, 0), false, ImGuiWindowFlags_NoMove);

        float padding = 16.0f;
        float icon_size = ImGuiLib::gMaterialIconsFontSize * 2.f;
        float cell_size = icon_size + padding + 40.f;

        float panel_width = ImGui::GetContentRegionAvail().x;
        int max_columns = (int)(panel_width / cell_size);
        if (max_columns < 1) max_columns = 1;

        ImVec2 start_pos = ImGui::GetCursorScreenPos();
        ImVec2 cursor = start_pos;
        int col = 0;

        for (int i = 0; i < mVisibleAssets.size(); i++)
        {
            Asset &asset = mVisibleAssets[i];
            ImGui::PushID(i);

            ImVec2 cell_min = cursor;
            ImVec2 cell_max = ImVec2(cursor.x + cell_size, cursor.y + cell_size);

            // draw invisible button for input
            ImGui::SetCursorScreenPos(cell_min);
            // an asset is selected by a click, the press and the release on it: the press alone may start a drag, and an asset that is
            // dragged to a field of the Inspector leaves the selection, and what the Inspector shows, as it is
            bool clicked = ImGui::InvisibleButton("asset", ImVec2(cell_size, cell_size));
            bool hovered = ImGui::IsItemHovered();
            bool double_clicked = hovered && ImGui::IsMouseDoubleClicked(0);

            if (clicked)
            {
                mSelection->SelectAsset(asset.mPath);
            }
            if (double_clicked)
            {
                DebugLog::Info("Open asset: {}", asset.mName);
            }

            // drag-drop source
            if (ImGui::BeginDragDropSource())
            {
                ImGui::Text("%s", asset.mName.c_str());
                ImGui::SetDragDropPayload(sAssetPayload, asset.mPath.c_str(), asset.mPath.size() + 1);
                ImGui::EndDragDropSource();
            }

            // hover / selection highlight
            if (hovered || mSelection->IsAssetSelected(asset.mPath))
            {
                ImGui::GetWindowDrawList()->AddRectFilled(
                    cell_min,
                    cell_max,
                    IM_COL32(255, 255, 255, 50),
                    4.f
                );
            }

            // drag-selection
            if (drag_selecting)
            {
                ImVec2 drag_min = ImGui::GetMousePos();
                ImVec2 drag_max = drag_start;
                ImRect selection_rect(drag_min, drag_max);
                if (selection_rect.Contains(cell_min))
                {
                    drag_selected = i;
                }
            }

            // draw icon centered
            ImGui::PushFont(NULL, icon_size);
            ImVec2 icon_pos = ImVec2(cell_min.x + (cell_size - ImGui::CalcTextSize(asset.mIcon).x) / 2.f, cell_min.y);
            ImGui::SetCursorScreenPos(icon_pos);
            ImGui::Text("%s", asset.mIcon);
            ImGui::PopFont();

            // draw name (with optional rename)
            ImGui::SetCursorScreenPos(ImVec2(cell_min.x, cell_min.y + icon_size + 20.f));
            float icon_width = 90.0f;
            std::string &label = asset.mName;

            // calculate sizing for layout
            float fullTextWidth = ImGui::CalcTextSize(label.c_str()).x;
            float displayWidth = (fullTextWidth > icon_width) ? icon_width : fullTextWidth;

            // this covers the area from the top of the icon to the bottom of the text
            ImVec2 text_render_pos = ImGui::GetCursorScreenPos();
            ImRect total_cell_bb(icon_pos, ImVec2(text_render_pos.x + icon_width, text_render_pos.y + ImGui::GetTextLineHeight()));

            // center the cursor so the text/input box is aligned under the icon
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (icon_width - displayWidth) * 0.5f);

            /*if (asset.mRenaming) @@REVIEW@@ renaming is currently broken, need to review this
            {
                // rename mode with input box
                char buf[256];
                strcpy_s(buf, label.c_str());

                ImGui::PushItemWidth(icon_width);
                if (ImGui::InputText("##rename", buf, sizeof(buf), ImGuiInputTextFlags_EnterReturnsTrue))
                {
                    asset.mName = buf;
                    asset.mRenaming = false;
                }

                // give focus to the box automatically when renaming starts
                if (ImGui::IsItemVisible() && !ImGui::IsAnyItemActive())
                    ImGui::SetKeyboardFocusHere(-1);

                ImGui::PopItemWidth();
            }
            else
            {*/
                // display mode truncated with ...
                ImVec2 pos = ImGui::GetCursorScreenPos();
                ImRect total_bb(pos, ImVec2(pos.x + icon_width, pos.y + ImGui::GetTextLineHeight()));

                // render the ellipsis text 
                ImGui::RenderTextEllipsis(ImGui::GetWindowDrawList(),
                    total_bb.Min,
                    total_bb.Max,
                    total_bb.Max.x,
                    label.c_str(),
                    NULL,
                    NULL);

                // register the item size so the layout cursor advances properly
                ImGui::ItemSize(total_bb.GetSize(), 0.0f);

                // register the item ID and bounding box for interaction (hover/click)
                if (ImGui::ItemAdd(total_bb, ImGui::GetID(label.c_str())))
                {
                    if (ImGui::IsItemHovered())
                    {
                        // right-click to trigger renaming @@REVIEW@@ renaming broken for now, need to review this
                        /*if (ImGui::IsMouseClicked(1))
                        {
                            asset.mRenaming = true;
                        }*/

                        // show tooltip only if the text was actually truncated
                        if (fullTextWidth > icon_width)
                        {
                            ImGui::BeginTooltip();
                            ImGui::TextUnformatted(label.c_str());
                            ImGui::EndTooltip();
                        }
                    }
                }
            //}

            // move cursor for next asset
            col++;
            if (col >= max_columns)
            {
                col = 0;
                cursor.x = start_pos.x;
                cursor.y += cell_size + padding;
            }
            else
            {
                cursor.x += cell_size + padding;
            }

            ImGui::PopID();
        }

        // the last asset the drag went over is selected, once per frame
        if (drag_selected >= 0)
        {
            mSelection->SelectAsset(mVisibleAssets[drag_selected].mPath);
        }

        // drag-selection logic (mouse held down in empty space), a click in the empty space of the panel also leaves no asset selected,
        // a click anywhere else is not a drag over the assets
        if (ImGui::IsMouseClicked(0))
        {
            drag_selecting = ImGui::IsWindowHovered() && !ImGui::IsAnyItemHovered();
            drag_start = ImGui::GetMousePos();
            if (drag_selecting && !mSelection->GetAssetPath().empty())
            {
                mSelection->Clear();
            }
        }
        if (!ImGui::IsMouseDown(0)) drag_selecting = false;

        ImGui::EndChild();
    }

    /// find the child of a node by its name, NoKey when there is none
    AssetTree::KeyType FindChild(AssetTree::KeyType parentKey, const std::string &name) const
    {
        auto parentIt = mAssetTree.find(parentKey);
        if (parentIt != mAssetTree.end())
        {
            auto childIt = parentIt->second.mData.mChildren.find(name);
            if (childIt != parentIt->second.mData.mChildren.end())
            {
                return childIt->second;
            }
        }
        return AssetTree::NoKey;
    }

    /// add a child to a node, a child that already has the name is kept, with what is under it
    AssetTree::KeyType AddChild(AssetTree::KeyType parentKey, const std::string &name, bool isFolder)
    {
        AssetTree::KeyType key = FindChild(parentKey, name);
        if (key == AssetTree::NoKey)
        {
            key = mAssetTree.insert(parentKey, AssetTreeNode { name, isFolder })->first;
            mAssetTree.find(parentKey)->second.mData.mChildren.emplace(name, key);
        }
        return key;
    }

    /// remove the child of a node by its name, with everything under it
    void RemoveChild(AssetTree::KeyType parentKey, const std::string &name)
    {
        auto parentIt = mAssetTree.find(parentKey);
        if (parentIt != mAssetTree.end())
        {
            auto childIt = parentIt->second.mData.mChildren.find(name);
            if (childIt != parentIt->second.mData.mChildren.end())
            {
                const AssetTree::KeyType key = childIt->second;
                parentIt->second.mData.mChildren.erase(childIt);
                mAssetTree.erase(key);
            }
        }
    }

    /// get the node of a folder from its path, the missing folders of the path are added when asked, otherwise the result is NoKey
    AssetTree::KeyType FolderKey(const std::filesystem::path &folderPath, bool add)
    {
        AssetTree::KeyType key = mAssetTree.roots().front();
        for (const auto &part : folderPath)
        {
            key = add ? AddChild(key, part.generic_string(), true) : FindChild(key, part.generic_string());
            if (key == AssetTree::NoKey)
            {
                break;
            }
        }
        return key;
    }

    /// make the nodes under a folder match the content of the folder on the disk, the nodes of what is still there are kept
    void SyncFolder(AssetTree::KeyType folderKey, const std::filesystem::path &folderPath)
    {
        // the asset info files are not shown
        std::unordered_map<std::string, bool> entries;
        for (const FileSystem::FileEntry &entry : FileSystem::ListFiles(folderPath))
        {
            if (ToLower(std::filesystem::path(entry.mName).extension().generic_string()) != ".info")
            {
                entries.emplace(entry.mName, entry.mAttributes.mFlags.Has(FileSystem::Flag::Directory));
            }
        }

        std::vector<std::string> removed;
        auto folderIt = mAssetTree.find(folderKey);
        if (folderIt != mAssetTree.end())
        {
            for (const auto &[name, key] : folderIt->second.mData.mChildren)
            {
                if (!entries.contains(name))
                {
                    removed.push_back(name);
                }
            }
        }
        for (const std::string &name : removed)
        {
            RemoveChild(folderKey, name);
        }

        for (const auto &[name, isFolder] : entries)
        {
            const AssetTree::KeyType key = AddChild(folderKey, name, isFolder);
            if (isFolder)
            {
                SyncFolder(key, folderPath / name);
            }
        }
    }

    /// keep the selection on the selected asset when it, or a folder it is in, was renamed, or leave no asset selected when it was removed
    /// (an empty new path)
    void FollowSelection(const std::string &oldPath, const std::string &path)
    {
        const std::string selected = mSelection->GetAssetPath();
        std::string rest;
        if (selected.starts_with(oldPath + "/"))
        {
            rest = selected.substr(oldPath.size());
        }
        else if (!mSelection->IsAssetSelected(oldPath))
        {
            return;
        }
        if (path.empty())
        {
            mSelection->Clear();
        }
        else
        {
            mSelection->SelectAsset(path + rest);
        }
    }

    /// process asset changes
    void ProcessAssetChanges(std::vector<AssetManager::AssetChange> &&assetBatch)
    {
        // the visible folder may have changed
        mVisibleDirty = true;

        for (const auto &item : assetBatch)
        {
            const std::filesystem::path oldFilePath = item.mOldName;
            const std::filesystem::path filePath = item.mName;
            const std::string oldFileName = oldFilePath.filename().generic_string();
            const std::string fileName = filePath.filename().generic_string();
            const bool isDirectory = item.mAttributes.mFlags.Has(FileSystem::Flag::Directory);
            AssetTree::KeyType key;
            AssetTree::KeyType parentKey;
            switch (item.mChange)
            {
            case FileSystem::Change::Added:
                // items can be added out of order (a directory after its content) and more than once, a node is added only when it is missing
                AddChild(FolderKey(filePath.parent_path(), true), fileName, isDirectory);

                DebugLog::Info("Added: {}", item.mName);
                break;

            case FileSystem::Change::Modified:
                DebugLog::Info("Modified: {}", item.mName);
                break;

            case FileSystem::Change::Renamed:
                parentKey = FolderKey(filePath.parent_path(), true);
                key = FindChild(FolderKey(oldFilePath.parent_path(), false), oldFileName);
                if ((key != AssetTree::NoKey) && (oldFilePath.parent_path() == filePath.parent_path()))
                {
                    // the node is renamed in place, it keeps its key and what is under it: the rename of a directory is a single change,
                    // no change follows for its content
                    if (oldFileName != fileName)
                    {
                        RemoveChild(parentKey, fileName);
                        auto &parentData = mAssetTree.find(parentKey)->second.mData;
                        parentData.mChildren.erase(oldFileName);
                        parentData.mChildren.emplace(fileName, key);
                        mAssetTree.find(key)->second.mData.mFilename = fileName;
                    }
                }
                else
                {
                    // moved to another folder, or the old node is unknown: the content of a directory is read from the disk
                    RemoveChild(FolderKey(oldFilePath.parent_path(), false), oldFileName);
                    key = AddChild(parentKey, fileName, isDirectory);
                    if (isDirectory)
                    {
                        SyncFolder(key, filePath);
                    }
                }

                FollowSelection(item.mOldName, item.mName);

                DebugLog::Info("Renamed: {} -> {}", item.mOldName, item.mName);
                break;

            case FileSystem::Change::Removed:
                RemoveChild(FolderKey(filePath.parent_path(), false), fileName);
                FollowSelection(item.mName, "");

                DebugLog::Info("Removed: {}", item.mName);
                break;

            case FileSystem::Change::Rescan:
                // the changes of the folder were lost, its nodes are made to match the disk
                SyncFolder(AddChild(FolderKey(filePath.parent_path(), true), fileName, true), filePath);

                DebugLog::Info("Rescan: {}", item.mName);
                break;
            }
        }
    }

    /// run editor content
    void Run()
    {
        if (mWindowOpen)
        {
            if (!ImGui::Begin(sName, &mWindowOpen, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoFocusOnAppearing))
            {
                ImGui::End();
                return;
            }

            Draw();

            ImGui::End();
        }
    }

    /// return editor content window visibility
    bool Visible()
    {
        return mWindowOpen;
    }

    /// set editor content window visibility
    void Show(bool visible)
    {
        mWindowOpen = visible;
    }

private:
    /// editor content dialog name
    inline static const char *sName = "Content";

    /// type of the drag and drop payload of an asset
    inline static const char *sAssetPayload = "ASSET";

    /// selection of the editor
    EditorSelectionPtr mSelection;

    /// asset node tree
    AssetTree mAssetTree;

    /// currently visible node key
    AssetTree::KeyType mVisibleKey = AssetTree::NoKey;

    /// assets of the visible folder, sorted by name
    std::vector<Asset> mVisibleAssets;

    /// whether mVisibleAssets needs to be rebuilt
    bool mVisibleDirty = true;

    /// window open bool
    bool mWindowOpen;
};

//==============================================================================================================================================================================

/// constructs editor
EditorContent::EditorContent(const EditorSelectionPtr &selection) : mImpl(EditorContent::Impl::MakeUniquePtr(selection)) {}

/// destructor
EditorContent::~EditorContent() = default;

/// creates a smart pointer version of the editor content
EditorContentPtr EditorContent::MakePtr(const EditorSelectionPtr &selection)
{
    return EditorContentPtr(new EditorContent(selection));
}

/// shutdown editor content
void EditorContent::Shutdown()
{
    mImpl->Shutdown();
}

/// editor content dialog name
const char *EditorContent::Name()
{
    return Impl::Name();
}

/// type of the drag and drop payload of an asset dragged from the panel
const char *EditorContent::AssetPayload()
{
    return Impl::AssetPayload();
}

/// process asset changes
void EditorContent::ProcessAssetChanges(std::vector<AssetManager::AssetChange> &&assetBatch)
{
    mImpl->ProcessAssetChanges(std::move(assetBatch));
}

/// run editor content
void EditorContent::Run()
{
    mImpl->Run();
}

/// return editor content window visibility
bool EditorContent::Visible()
{
    return mImpl->Visible();
}

/// set editor content window visibility
void EditorContent::Show(bool visible)
{
    mImpl->Show(visible);
}
#endif
