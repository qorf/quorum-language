package plugins.quorum.Libraries.Interface.Accessibility.IOS;

import java.text.BreakIterator;
import org.robovm.apple.foundation.NSObject;
import org.robovm.apple.uikit.UITextDirection;
import org.robovm.apple.uikit.UITextGranularity;
import org.robovm.apple.uikit.UITextInputTokenizer;
import org.robovm.apple.uikit.UITextPosition;
import org.robovm.apple.uikit.UITextRange;
import org.robovm.apple.uikit.UITextStorageDirection;
import org.robovm.apple.uikit.UITextLayoutDirection;
import quorum.Libraries.Interface.Controls.TextBox_;

/*
    Finds the characters, words, sentences, lines and paragraphs of a text
    box's text for UITextInput, so VoiceOver can move through it by each.
    Lines are the box's own lines, as it draws them (wrapped lines too);
    paragraphs end at the box's line separator; words and sentences come
    from Java's BreakIterator.

    UIKit's own UITextInputStringTokenizer needs a UIResponder, and a text
    box's accessibility element isn't one, so this does that work.
 */
public class TextBoxTokenizer extends NSObject implements UITextInputTokenizer {
    private final TextBox_ box;

    public TextBoxTokenizer(TextBox_ box) {
        this.box = box;
    }

    private String Text() {
        String text = box.GetText();
        return text == null ? "" : text;
    }

    // True for the directions that go toward the text's end.
    private static boolean IsForward(UITextDirection direction) {
        long value = direction == null ? 0 : direction.value();
        return value == UITextStorageDirection.Forward.value()
            || value == UITextLayoutDirection.Right.value()
            || value == UITextLayoutDirection.Down.value();
    }

    /*
        The unit (start and end index) that holds an index, or null when the
        index is between units (such as the spaces between words).
     */
    private int[] UnitAt(int index, UITextGranularity granularity, boolean forward) {
        String text = Text();
        int length = text.length();
        index = Math.max(0, Math.min(index, length));
        if (granularity == UITextGranularity.Document) {
            return new int[] {0, length};
        }
        if (granularity == UITextGranularity.Line) {
            if (length == 0) {
                return new int[] {0, 0};
            }
            int probe = forward || index == 0 ? Math.min(index, length - 1) : index - 1;
            int line = box.GetLineIndexOfCharacter(probe);
            return new int[] {box.GetIndexOfLine(line), Math.min(length, box.GetLineEndIndex(line))};
        }
        if (granularity == UITextGranularity.Paragraph) {
            String separator = box.GetLineSeparator();
            if (separator == null || separator.isEmpty()) {
                separator = "\n";
            }
            int probe = forward || index == 0 ? index : index - 1;
            int start = probe <= 0 ? -1 : text.lastIndexOf(separator, probe - 1);
            start = start < 0 ? 0 : start + separator.length();
            if (start > probe) {
                start = probe;
            }
            int end = text.indexOf(separator, probe);
            end = end < 0 ? length : end;
            return new int[] {start, end};
        }
        if (length == 0) {
            return null;
        }
        BreakIterator breaks;
        if (granularity == UITextGranularity.Word) {
            breaks = BreakIterator.getWordInstance();
        } else if (granularity == UITextGranularity.Sentence) {
            breaks = BreakIterator.getSentenceInstance();
        } else {
            breaks = BreakIterator.getCharacterInstance();
        }
        breaks.setText(text);
        int probe = forward || index == 0 ? Math.min(index, length - 1) : index - 1;
        int end = breaks.following(probe);
        int start = breaks.previous();
        if (end == BreakIterator.DONE) {
            end = length;
        }
        if (start == BreakIterator.DONE) {
            start = 0;
        }
        if (granularity == UITextGranularity.Word && text.substring(start, end).trim().isEmpty()) {
            return null;
        }
        return new int[] {start, end};
    }

    @Override
    public UITextRange getRangeEnclosingPosition(UITextPosition position, UITextGranularity granularity, UITextDirection direction) {
        int[] unit = UnitAt(TextOffsetPosition.OffsetOf(position), granularity, IsForward(direction));
        return unit == null ? null : new TextOffsetRange(unit[0], unit[1]);
    }

    @Override
    public boolean isPositionAtBoundary(UITextPosition position, UITextGranularity granularity, UITextDirection direction) {
        int index = TextOffsetPosition.OffsetOf(position);
        boolean forward = IsForward(direction);
        // At a unit's end going forward, or at its start going backward.
        int[] unit = UnitAt(index, granularity, !forward);
        if (unit == null) {
            return false;
        }
        return forward ? unit[1] == index : unit[0] == index;
    }

    @Override
    public UITextPosition getPosition(UITextPosition position, UITextGranularity granularity, UITextDirection direction) {
        int index = TextOffsetPosition.OffsetOf(position);
        int length = Text().length();
        boolean forward = IsForward(direction);
        if (forward ? index >= length : index <= 0) {
            return null;
        }
        // Move to the boundary of the next unit in the direction, stepping
        // over the gaps between units (spaces between words).
        int at = index;
        while (forward ? at < length : at > 0) {
            int[] unit = UnitAt(at, granularity, forward);
            if (unit != null) {
                int target = forward ? unit[1] : unit[0];
                if (target != index) {
                    return new TextOffsetPosition(target);
                }
            }
            at = forward ? at + 1 : at - 1;
        }
        return new TextOffsetPosition(at);
    }

    @Override
    public boolean isPositionWithinTextUnit(UITextPosition position, UITextGranularity granularity, UITextDirection direction) {
        int index = TextOffsetPosition.OffsetOf(position);
        int[] unit = UnitAt(index, granularity, IsForward(direction));
        return unit != null && unit[0] < index && index < unit[1];
    }
}
