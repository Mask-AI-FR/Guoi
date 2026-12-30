// Drawings: small line icons for buttons, a coloured one per file type, the logo.
#pragma once

#include "look/tokens.hpp"

#include <bamboo/ui/element.hpp>

#include <string>
#include <string_view>

namespace guoi::look {

// A line icon in one colour. Good sizes: 14 to 17 in buttons and rows, 13 for
// chevrons. An unknown name gives an empty box of the same size, and a line in
// the terminal the app was started from. The names are those of ProIcons:
//
// Add AddCircle AlertCircle AlertTriangle ArrowClockwise ArrowDown ArrowDownload ArrowEnter ArrowExport
// ArrowImport ArrowLeft ArrowMaximize ArrowMinimize ArrowRedo ArrowRight ArrowSort ArrowSwap ArrowSync
// ArrowUndo ArrowUp ArrowUpload Bell Bolt Book Bookmark Box Braces Brackets Branch BranchCompare
// BranchFork BranchFork2 BranchPullRequest Brightness Broom Bug BulletList BulletListTree Cancel
// CancelCircle CheckboxChecked CheckboxIndeterminate CheckboxUnchecked Checkmark CheckmarkCircle
// ChevronDown ChevronLeft ChevronRight ChevronUp ChromeRestore Circle CircleSmall Clipboard
// ClipboardPaste Clock CloudArrowDown CloudArrowUp Code ColorPalette Comment Component Compose Computer
// Copy Cube Cut DarkTheme Database Delete Diff DotCircle Eye EyeOff File FileAdd FileMultiple FileText
// Filter FilterCancel Folder FolderAdd FolderMultiple FolderOpen GitCommit Globe HardDrive Hash History
// Home Info Keyboard KeyboardCommand Layers Library Lightbulb Link Location Lock LockOpen Menu Moon More
// MoreVertical Open Paintbrush PanelBottom PanelLeft PanelRight Pause Pencil Pin PinOff Play PlayCircle
// Power Prohibited Question QuestionCircle RecordStop RegularExpression Save SaveMultiple Search
// SearchCancel Server Settings Sparkle SplitHorizontal SplitVertical Square Star Subtract Symbols Tag
// Target Terminal Text TextCaseTitle TextClearFormatting TextFont TextFontSize TextIndentDecrease
// TextIndentIncrease TextNumberList Timer Tune Window WindowAdd WindowMultiple Wrench ZoomIn ZoomOut
//
// Which one for what: rename = Pencil, stop = RecordStop, refresh = ArrowClockwise, undo = ArrowUndo,
// replace = ArrowSwap, close = Cancel, minimise = Subtract, make big = Square, back to normal =
// ChromeRestore, light = Brightness, dark = Moon, whole words = Text, big and small letters = TextCaseTitle,
// side by side = SplitHorizontal, one above the other = SplitVertical.
[[nodiscard]] bamboo::Element icon(std::string_view name, float size, Color colour);

// By file name: "main.py", "Dockerfile", ".gitignore". A whole path works too.
[[nodiscard]] bamboo::Element file_icon(std::string_view file_name, float size = 16);

[[nodiscard]] bamboo::Element logo(float size);
// The logo as SVG text, for the icon of the window. Below 40 pixels it has no fine details.
[[nodiscard]] const std::string& logo_svg(float size);

} // namespace guoi::look
