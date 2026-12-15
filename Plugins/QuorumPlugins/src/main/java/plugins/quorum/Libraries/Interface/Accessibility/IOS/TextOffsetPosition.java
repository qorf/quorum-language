package plugins.quorum.Libraries.Interface.Accessibility.IOS;

import org.robovm.apple.uikit.UITextPosition;

/*
    A place in a text box's text for UITextInput: a character index, from 0
    (before the first character) to the text's length (after the last).
 */
public class TextOffsetPosition extends UITextPosition {
    private final int offset;

    public TextOffsetPosition(int offset) {
        this.offset = offset;
    }

    public int GetOffset() {
        return offset;
    }

    // The index of any position: one of these, or 0 for one UIKit made.
    public static int OffsetOf(UITextPosition position) {
        return position instanceof TextOffsetPosition ? ((TextOffsetPosition) position).offset : 0;
    }
}
