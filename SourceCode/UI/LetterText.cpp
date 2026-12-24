#include "UI/LetterText.h"

namespace Abomination::UI
{
    std::string FormatLetterText(std::string_view text)
    {
        std::string result;
        std::string paragraph;
        const auto endParagraph = [&result, &paragraph]
        {
            if (!paragraph.empty())
                result += "<p>" + paragraph + "</p>";
            paragraph.clear();
        };

        // Line by line; the \r of the line ends of Windows is left out.
        while (!text.empty())
        {
            const std::size_t end = text.find('\n');
            std::string_view line = text.substr(0, end);
            text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
            if (line.ends_with('\r'))
                line.remove_suffix(1);

            if (line.empty())
            {
                endParagraph();
                continue;
            }
            if (!paragraph.empty())
                paragraph += ' ';
            for (const char character : line)
            {
                if (character == '&')
                    paragraph += "&amp;";
                else if (character == '<')
                    paragraph += "&lt;";
                else if (character == '>')
                    paragraph += "&gt;";
                else
                    paragraph += character;
            }
        }
        endParagraph();
        return result;
    }
}
