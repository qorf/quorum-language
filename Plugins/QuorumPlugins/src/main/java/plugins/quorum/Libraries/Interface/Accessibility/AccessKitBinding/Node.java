package plugins.quorum.Libraries.Interface.Accessibility.AccessKitBinding;

/*
    One accessibility node, holding the native node's pointer until it is
    added to a TreeUpdate (which takes it; this object is then used up).
    drop() frees a node that was never added; it does nothing to one that
    was. Every other method throws IllegalStateException once the node is
    used up.

    Strings go to AccessKit as UTF-8. A null string or array clears the
    property.
*/
public final class Node {
    long ptr;

    // The children named so far, kept on the Java side as well, so a
    // TreeUpdate can be checked against AccessKit's rules before it is sent
    // (MacAccessibility's UpdateCheck). The native node has no way to read
    // them back.
    private long[] childIds = new long[0];
    private int childCount = 0;

    public Node(Role role) {
        ptr = nativeNew(role.value);
    }

    public void drop() {
        if (ptr != 0) {
            nativeDrop(ptr);
            ptr = 0;
        }
    }

    public void addAction(Action action) {
        checkActive();
        nativeAddAction(ptr, action.value);
    }

    public void setLabel(String value) {
        checkActive();
        nativeSetLabel(ptr, Util.bytesFromString(value));
    }

    public void setDescription(String value) {
        checkActive();
        nativeSetDescription(ptr, Util.bytesFromString(value));
    }

    public void setValue(String value) {
        checkActive();
        nativeSetValue(ptr, Util.bytesFromString(value));
    }

    /*
        What VoiceOver calls the item instead of its role's name, such as
        "terrain" or "block" (Item:GetAccessibilityRoleDescription).
    */
    public void setRoleDescription(String value) {
        checkActive();
        nativeSetRoleDescription(ptr, Util.bytesFromString(value));
    }

    public void setAccessKey(String value) {
        checkActive();
        nativeSetAccessKey(ptr, Util.bytesFromString(value));
    }

    public void setKeyboardShortcut(String value) {
        checkActive();
        nativeSetKeyboardShortcut(ptr, Util.bytesFromString(value));
    }

    /*
        Any text the program likes. AccessKit's macOS adapter gives it to
        VoiceOver as the element's identifier; Quorum puts the node id there
        (see MacAccessibilityExtras).
    */
    public void setAuthorId(String value) {
        checkActive();
        nativeSetAuthorId(ptr, Util.bytesFromString(value));
    }

    public void setBounds(Rect value) {
        checkActive();
        nativeSetBounds(ptr, value.x0, value.y0, value.x1, value.y1);
    }

    public void addChild(NodeId id) {
        checkActive();
        nativeAddChild(ptr, id.value);
        if (childCount == childIds.length) {
            childIds = java.util.Arrays.copyOf(childIds, Math.max(4, childCount * 2));
        }
        childIds[childCount] = id.value;
        childCount = childCount + 1;
    }

    /* The ids of the children named so far, in order. */
    public long[] getChildIds() {
        return java.util.Arrays.copyOf(childIds, childCount);
    }

    public void clearChildren() {
        checkActive();
        nativeClearChildren(ptr);
        childCount = 0;
    }

    public void setChildren(Iterable<NodeId> ids) {
        clearChildren();
        for (NodeId id : ids) {
            addChild(id);
        }
    }

    /*
        Names a node whose text describes this one, such as a control's open
        tooltip. The native side needs Mac.so built with nativeAddDescribedBy;
        with an older Mac.so the relation is left out, once noted, and
        everything else still works.
    */
    public void addDescribedBy(NodeId id) {
        checkActive();
        if (!describedByAvailable) {
            return;
        }
        try {
            nativeAddDescribedBy(ptr, id.value);
        } catch (UnsatisfiedLinkError error) {
            describedByAvailable = false;
            java.util.logging.Logger.getLogger(Node.class.getName()).log(java.util.logging.Level.WARNING,
                "Mac.so has no nativeAddDescribedBy, so tooltips aren't tied to their controls for VoiceOver. Rebuild the native library to add it.");
        }
    }

    // False once an older Mac.so turns out not to have nativeAddDescribedBy.
    private static boolean describedByAvailable = true;

    public void setToggled(Toggled value) {
        checkActive();
        nativeSetToggled(ptr, value.value);
    }

    public void setLive(Live value) {
        checkActive();
        nativeSetLive(ptr, value.value);
    }

    public void setTextDirection(TextDirection value) {
        checkActive();
        nativeSetTextDirection(ptr, value.value);
    }

    public void setNumericValue(double value) {
        checkActive();
        nativeSetNumericValue(ptr, value);
    }

    public void setMinNumericValue(double value) {
        checkActive();
        nativeSetMinNumericValue(ptr, value);
    }

    public void setMaxNumericValue(double value) {
        checkActive();
        nativeSetMaxNumericValue(ptr, value);
    }

    public void setNumericValueStep(double value) {
        checkActive();
        nativeSetNumericValueStep(ptr, value);
    }

    public void setNumericValueJump(double value) {
        checkActive();
        nativeSetNumericValueJump(ptr, value);
    }

    public void setTextSelection(TextSelection value) {
        checkActive();
        nativeSetTextSelection(ptr,
            value.anchor.node.value, value.anchor.characterIndex,
            value.focus.node.value, value.focus.characterIndex);
    }

    /* Each character's length in UTF-8 bytes (a text run). */
    public void setCharacterLengths(byte[] value) {
        checkActive();
        nativeSetCharacterLengths(ptr, value);
    }

    /*
        The index of the character where each word starts, counting
        characters as in setCharacterLengths, in increasing order (a text
        run). Read as unsigned bytes, so up to 255. Replaces the old
        setWordLengths.
    */
    public void setWordStarts(byte[] value) {
        checkActive();
        nativeSetWordStarts(ptr, value);
    }

    public void setCharacterPositions(float[] value) {
        checkActive();
        nativeSetCharacterPositions(ptr, value);
    }

    public void setCharacterWidths(float[] value) {
        checkActive();
        nativeSetCharacterWidths(ptr, value);
    }

    /* 1-based. */
    public void setPositionInSet(int value) {
        checkActive();
        nativeSetPositionInSet(ptr, value);
    }

    public void setSizeOfSet(int value) {
        checkActive();
        nativeSetSizeOfSet(ptr, value);
    }

    /* The depth in a tree or the level of a heading, 1-based. */
    public void setLevel(int value) {
        checkActive();
        nativeSetLevel(ptr, value);
    }

    public void setExpanded(boolean value) {
        checkActive();
        nativeSetExpanded(ptr, value);
    }

    public void setSelected(boolean value) {
        checkActive();
        nativeSetSelected(ptr, value);
    }

    /*
        Rich text (TextboxKit, when a text box has a structure). AccessKit
        reports these to VoiceOver in attributed text, inherited by the text
        runs inside the node that sets them.
    */

    /* The font weight, such as 700 for bold (CSS font-weight numbers). */
    public void setFontWeight(float value) {
        checkActive();
        nativeSetFontWeight(ptr, value);
    }

    public void setItalic() {
        checkActive();
        nativeSetItalic(ptr);
    }

    /* A solid underline. */
    public void setUnderline() {
        checkActive();
        nativeSetUnderline(ptr);
    }

    /* A solid line through the text. */
    public void setStrikethrough() {
        checkActive();
        nativeSetStrikethrough(ptr);
    }

    /* A link's address. */
    public void setUrl(String value) {
        checkActive();
        nativeSetUrl(ptr, Util.bytesFromString(value));
    }

    /* A language tag, such as en or fr-CA. */
    public void setLanguage(String value) {
        checkActive();
        nativeSetLanguage(ptr, Util.bytesFromString(value));
    }

    /* A list's marker style: one of the LIST_STYLE_ values. */
    public void setListStyle(int value) {
        checkActive();
        nativeSetListStyle(ptr, value);
    }

    /* AccessKit's list styles (accesskit_list_style). */
    public static final int LIST_STYLE_CIRCLE = 0;
    public static final int LIST_STYLE_DISC = 1;
    public static final int LIST_STYLE_IMAGE = 2;
    public static final int LIST_STYLE_NUMERIC = 3;
    public static final int LIST_STYLE_SQUARE = 4;
    public static final int LIST_STYLE_OTHER = 5;

    /* Raised or lowered text: one of the VERTICAL_OFFSET_ values. */
    public void setVerticalOffset(int value) {
        checkActive();
        nativeSetVerticalOffset(ptr, value);
    }

    /* AccessKit's vertical offsets (accesskit_vertical_offset). */
    public static final int VERTICAL_OFFSET_SUBSCRIPT = 0;
    public static final int VERTICAL_OFFSET_SUPERSCRIPT = 1;

    /* A table's row and column counts, and a row's or cell's 0-based indexes. */
    public void setRowCount(int value) {
        checkActive();
        nativeSetRowCount(ptr, value);
    }

    public void setColumnCount(int value) {
        checkActive();
        nativeSetColumnCount(ptr, value);
    }

    public void setRowIndex(int value) {
        checkActive();
        nativeSetRowIndex(ptr, value);
    }

    public void setColumnIndex(int value) {
        checkActive();
        nativeSetColumnIndex(ptr, value);
    }

    /* Text that can be read and selected but not changed. */
    public void setReadOnly() {
        checkActive();
        nativeSetReadOnly(ptr);
    }

    /*
        The text runs before and after this one on the same line. AccessKit
        treats a run with no next run on its line as the end of a line, so
        a line made of several runs links them in order.
    */
    public void setNextOnLine(NodeId id) {
        checkActive();
        nativeSetNextOnLine(ptr, id.value);
    }

    public void setPreviousOnLine(NodeId id) {
        checkActive();
        nativeSetPreviousOnLine(ptr, id.value);
    }

    /*
        True if Mac.so has the rich text setters above. An older Mac.so,
        built before them, doesn't, and calling one would throw
        UnsatisfiedLinkError; TextboxKit then reports plain text, as before.
    */
    public static boolean hasRichText() {
        if (richTextChecked) {
            return richTextAvailable;
        }
        richTextChecked = true;
        long probe = 0;
        try {
            probe = nativeNew(Role.TEXT_RUN.value);
            nativeSetItalic(probe);
            nativeSetNextOnLine(probe, 1);
            richTextAvailable = true;
        } catch (UnsatisfiedLinkError error) {
            richTextAvailable = false;
            java.util.logging.Logger.getLogger(Node.class.getName()).log(java.util.logging.Level.WARNING,
                "Mac.so has no rich text setters, so text boxes report plain text to VoiceOver. Rebuild the native library to add them.");
        } finally {
            if (probe != 0) {
                nativeDrop(probe);
            }
        }
        return richTextAvailable;
    }

    private static boolean richTextChecked = false;
    private static boolean richTextAvailable = false;

    void checkActive() {
        Util.checkActive(ptr);
    }

    private static native long nativeNew(int role);

    private static native void nativeDrop(long ptr);

    private static native void nativeAddAction(long ptr, int action);

    private static native void nativeSetLabel(long ptr, byte[] value);

    private static native void nativeSetDescription(long ptr, byte[] value);

    private static native void nativeSetValue(long ptr, byte[] value);

    private static native void nativeSetRoleDescription(long ptr, byte[] value);

    private static native void nativeSetAccessKey(long ptr, byte[] value);

    private static native void nativeSetKeyboardShortcut(long ptr, byte[] value);

    private static native void nativeSetAuthorId(long ptr, byte[] value);

    private static native void nativeSetBounds(long ptr, double x0, double y0, double x1, double y1);

    private static native void nativeAddChild(long ptr, long id);

    private static native void nativeClearChildren(long ptr);
    private static native void nativeAddDescribedBy(long ptr, long id);

    private static native void nativeSetToggled(long ptr, int value);

    private static native void nativeSetLive(long ptr, int value);

    private static native void nativeSetTextDirection(long ptr, int value);

    private static native void nativeSetNumericValue(long ptr, double value);

    private static native void nativeSetMinNumericValue(long ptr, double value);

    private static native void nativeSetMaxNumericValue(long ptr, double value);

    private static native void nativeSetNumericValueStep(long ptr, double value);

    private static native void nativeSetNumericValueJump(long ptr, double value);

    private static native void nativeSetTextSelection(long ptr, long anchorNode, int anchorIndex, long focusNode, int focusIndex);

    private static native void nativeSetCharacterLengths(long ptr, byte[] value);

    private static native void nativeSetWordStarts(long ptr, byte[] value);

    private static native void nativeSetCharacterPositions(long ptr, float[] value);

    private static native void nativeSetCharacterWidths(long ptr, float[] value);

    private static native void nativeSetPositionInSet(long ptr, int value);

    private static native void nativeSetSizeOfSet(long ptr, int value);

    private static native void nativeSetLevel(long ptr, int value);

    private static native void nativeSetExpanded(long ptr, boolean value);

    private static native void nativeSetSelected(long ptr, boolean value);

    private static native void nativeSetFontWeight(long ptr, float value);

    private static native void nativeSetItalic(long ptr);

    private static native void nativeSetUnderline(long ptr);

    private static native void nativeSetStrikethrough(long ptr);

    private static native void nativeSetUrl(long ptr, byte[] value);

    private static native void nativeSetLanguage(long ptr, byte[] value);

    private static native void nativeSetListStyle(long ptr, int value);

    private static native void nativeSetVerticalOffset(long ptr, int value);

    private static native void nativeSetRowCount(long ptr, int value);

    private static native void nativeSetColumnCount(long ptr, int value);

    private static native void nativeSetRowIndex(long ptr, int value);

    private static native void nativeSetColumnIndex(long ptr, int value);

    private static native void nativeSetReadOnly(long ptr);

    private static native void nativeSetNextOnLine(long ptr, long id);

    private static native void nativeSetPreviousOnLine(long ptr, long id);
}
