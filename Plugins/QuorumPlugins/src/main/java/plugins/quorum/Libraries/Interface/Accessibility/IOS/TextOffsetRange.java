package plugins.quorum.Libraries.Interface.Accessibility.IOS;

import org.robovm.apple.uikit.UITextPosition;
import org.robovm.apple.uikit.UITextRange;

/*
    A range of a text box's text for UITextInput, from one character index
    to another, start first.
 */
public class TextOffsetRange extends UITextRange {
    private final TextOffsetPosition start;
    private final TextOffsetPosition end;

    public TextOffsetRange(int from, int to) {
        start = new TextOffsetPosition(Math.min(from, to));
        end = new TextOffsetPosition(Math.max(from, to));
    }

    @Override
    public boolean isEmpty() {
        return start.GetOffset() == end.GetOffset();
    }

    @Override
    public UITextPosition getStart() {
        return start;
    }

    @Override
    public UITextPosition getEnd() {
        return end;
    }

    public int GetStartOffset() {
        return start.GetOffset();
    }

    public int GetEndOffset() {
        return end.GetOffset();
    }

    // The indexes of any range: one of these, or 0 to 0 for one UIKit made.
    public static int StartOf(UITextRange range) {
        return range instanceof TextOffsetRange ? ((TextOffsetRange) range).GetStartOffset() : 0;
    }

    public static int EndOf(UITextRange range) {
        return range instanceof TextOffsetRange ? ((TextOffsetRange) range).GetEndOffset() : 0;
    }
}
