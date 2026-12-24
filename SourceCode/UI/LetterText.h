#pragma once

#include <string>
#include <string_view>

namespace Abomination::UI
{
    // The text of a letter of the story (Assets/Letters, plain UTF-8) as a document of RmlUi shows it: each paragraph in a
    // <p>, the signs & < > written so that RmlUi does not take them for tags. An empty line parts two paragraphs; a line
    // that ends inside a paragraph is only a space, so a file can be wrapped in any way.
    [[nodiscard]] std::string FormatLetterText(std::string_view text);
}
