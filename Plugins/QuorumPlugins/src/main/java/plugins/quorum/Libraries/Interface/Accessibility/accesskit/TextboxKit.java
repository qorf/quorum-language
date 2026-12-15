package plugins.quorum.Libraries.Interface.Accessibility.accesskit;

import plugins.quorum.Libraries.Interface.Accessibility.AccessKitBinding.*;
import java.util.ArrayList;
import java.util.Collections;
import java.util.HashSet;
import java.util.HashMap;
import java.util.logging.Level;
import java.util.logging.Logger;
import plugins.quorum.Libraries.Game.GameStateManager;
import quorum.Libraries.Game.DesktopDisplay_;
import quorum.Libraries.Game.Shapes.Rectangle_;
import quorum.Libraries.Containers.MultipleLineText_;
import quorum.Libraries.Interface.Controls.TextRange_;
import quorum.Libraries.Interface.Controls.TextStructure_;
import quorum.Libraries.Interface.Controls.TextBox_;
import quorum.Libraries.Interface.Selections.TextBoxSelection_;
import quorum.Libraries.Interface.Item_;

/*
    A TextBox for AccessKit. A box reports its text in one of two ways.

    Plain: each line on screen is one text run under the box. With word
    wrapping on, a wrapped line doesn't end with a line separator, and its
    run doesn't either, so the text AccessKit puts together is the box's.

    Structured: when the box has an accessible structure (a RichTextBox's
    headings, paragraphs, lists, links, styles and so on; see
    TextBox:GetAccessibleStructure), the box holds a tree: a node for each
    range, with the text runs inside. A run ends wherever a range starts or
    ends and at the end of each line, and the runs of one line are linked
    (next and previous on line), since AccessKit takes a line to be the runs
    linked that way. Styles go on the ranges' nodes, and the runs inside
    inherit them. Mac.so needs the rich text setters (Node.hasRichText);
    with an older one, every box is plain.

    A structured box is built again as a whole when its text or structure
    changes, since one edit can move every range after it.

    An editable structured box stays a text area, as Xcode's editor is:
    VoiceOver reads the line the caret moves to only in an editable text
    element, so a box made of static text can't echo the arrow keys
    (tested 2026-12-15). VoiceOver moves through it by words and characters.

    Document: a structured box that can't be edited is a group of parts,
    as a web page is, since VoiceOver moves through a text area by words
    and never stops on its parts. It is a plain group with no caret:
    AccessKit gives a node with the Document role the text of every run
    under it, and VoiceOver then moves through it by words and characters
    too. The rest of the text goes under labels, one for each stretch
    between the parts VoiceOver stops on, which VoiceOver reads as static
    text; paragraphs and styles (strong, emphasis and so on) are left out
    of the tree, so a paragraph with a bold word is still one piece of
    text.

    In both, the parts (headings, links, lists, quotes, code blocks,
    tables and pictures) carry their places on screen, so VoiceOver's
    cursor shows them, and they take VoiceOver's focus and scroll actions,
    which move the caret to them (a heading chosen from the rotor).
    Headings and links read their own text, as Quorum's other headings do
    (LabelKit). The places are sent again when the box scrolls
    (RichTextBox tells Accessibility:BoundsChanged).
*/
public class TextboxKit extends TextKitBase {
    /*
        TEMPORARY: logging for VoiceOver in rich text boxes (2026-12-15):
        no cursor box, whole paragraphs read as the caret moves, headings
        chosen from the rotor not scrolled to. Each kind of line is logged
        at most LOG_LIMIT times. Remove when those work.
    */
    private static final int LOG_LIMIT = 30;
    private static final HashMap<String, Integer> logged = new HashMap<String, Integer>();

    private static void Log(String kind, String message) {
        Integer count = logged.get(kind);
        int now = count == null ? 0 : count;
        if (now >= LOG_LIMIT) {
            return;
        }
        logged.put(kind, now + 1);
        Logger.getLogger(TextboxKit.class.getName()).log(Level.INFO, "RichText VoiceOver " + kind + ": " + message);
    }

    private static String Describe(Rect rect) {
        if (rect == null) {
            return "no bounds";
        }
        return "(" + Math.round(rect.x0) + ", " + Math.round(rect.y0) + ") to (" + Math.round(rect.x1) + ", " + Math.round(rect.y1) + ")";
    }

    private int dirtyLinesStart = 0;
    private int dirtyLinesEnd = -1;

    /*
        The ids of a structured box's parts carry this bit, so they never
        match a plain line's id (the box's id, then the line's index).
    */
    private static final long PART_FLAG = 0x80000000L;

    /* The character that stands for a picture in the text. */
    private static final String OBJECT_REPLACEMENT = "\uFFFC";

    /* The font weight of strong text; AccessKit reports 700 and up as bold. */
    private static final float BOLD_WEIGHT = 700;

    /*
        A node of a structured box: a range's node, or a text run (range is
        null). A range that starts inside another and ends past it is split
        in two, so two parts may share a range.
    */
    private static final class Part {
        int index;
        int start;
        int end;
        TextRange_ range;
        ArrayList<Part> children = new ArrayList<Part>();
        // For runs: the line they are on, and the runs before and after on it.
        int line;
        Part previousOnLine;
        Part nextOnLine;

        // A label over runs and styles, in a document (WrapText).
        boolean label;
        // For runs in a document: the label they are under, or null.
        Part owner;

        Part(TextRange_ range, int start, int end) {
            this.range = range;
            this.start = start;
            this.end = end;
        }
    }

    /* Whether the last layout was structured. */
    private boolean structured = false;
    /* Whether the last layout was a document: structured and read only. */
    private boolean document = false;
    /*
        Where the box and its first line were when the parts' places were
        last sent; they are sent again when either moves (scrolling).
    */
    private double sentBoxX = Double.NaN;
    private double sentBoxY = Double.NaN;
    private double sentFirstLineY = Double.NaN;
    /* The box's width at the last layout: a new width wraps the lines anew. */
    private double laidOutWidth = Double.NaN;
    /*
        In a document, the label holding the caret, sent with the caret and
        selection (the part of them inside it), so VoiceOver reads what the
        arrow keys move over; and the selection it was sent with.
    */
    private Part caretLabel = null;
    private int sentCaretStart = -1;
    private int sentCaretEnd = -1;
    private boolean layoutDirty = true;
    /* Every part is sent with the next update, after a new layout. */
    private boolean sendAll = false;
    /* Every part except the root, in tree order (each before its children). */
    private ArrayList<Part> parts = new ArrayList<Part>();
    /* The text runs, in the order of the text. */
    private ArrayList<Part> runs = new ArrayList<Part>();
    /* The parts directly under the box. */
    private ArrayList<Part> topParts = new ArrayList<Part>();
    private String layoutText = "";
    private int[] layoutLineStarts = new int[] {0};
    /* The parts flagged as headings for the Mac runtime (MacAccessibilityExtras). */
    private HashSet<Long> headingsSent = new HashSet<Long>();
    /*
        Where each line started when the box was last built (plain boxes).
        Word wrapping can move the lines without an edit, when the box's
        width changes, and then the lines from the first one that moved are
        sent again.
    */
    private int[] sentLineStarts = null;

    public TextboxKit() {
        SetRole(Role.MULTILINE_TEXT_INPUT);
    }

    private NodeId GetLineID(int lineIndex) {
        long id = GetNodeID().value << 32;
        id |= (long)lineIndex;
        return new NodeId(id);
    }

    // The line a text run's id names (GetLineID), or -1 if it isn't one of this box's runs.
    private int GetLineIndex(NodeId lineID) {
        if ((lineID.value >>> 32) != GetNodeID().value || (lineID.value & PART_FLAG) != 0) {
            return -1;
        }
        return (int)(lineID.value & 0xffffffffL);
    }

    private NodeId GetPartID(Part part) {
        return new NodeId((GetNodeID().value << 32) | PART_FLAG | (long)part.index);
    }

    // The part an id names (GetPartID), or null if it isn't one of this box's parts.
    private Part GetPart(NodeId id) {
        if ((id.value >>> 32) != GetNodeID().value || (id.value & PART_FLAG) == 0) {
            return null;
        }
        int index = (int)(id.value & 0x7fffffffL);
        if (index >= parts.size()) {
            return null;
        }
        return parts.get(index);
    }

    private TextBox_ GetBox() {
        Item_ item = GetItem();
        if (item instanceof TextBox_) {
            return (TextBox_) item;
        }
        return null;
    }

    /*
        Whether the box is reported with its structure, laying it out again
        first if it changed. Switching between plain and structured sends
        everything again.
    */
    private boolean IsStructured() {
        TextBox_ box = GetBox();
        boolean now = false;
        TextStructure_ structure = null;
        if (box != null) {
            structure = box.GetAccessibleStructure();
            now = structure != null && structure.GetSize() > 0 && Node.hasRichText();
        }
        boolean documentNow = now && !box.IsEditable();
        if (documentNow != document) {
            document = documentNow;
            layoutDirty = true;
        }
        if (now != structured) {
            structured = now;
            layoutDirty = true;
            if (!now) {
                ForgetHeadings();
                parts = new ArrayList<Part>();
                runs = new ArrayList<Part>();
                topParts = new ArrayList<Part>();
                dirtyLinesStart = 0;
                dirtyLinesEnd = -1;
                sentLineStarts = null;
            }
        }
        if (now && layoutDirty) {
            Layout(box, structure);
        }
        return now;
    }

    /*
        SET_TEXT_SELECTION moves the caret or the selection. Its positions
        are a run and a character in it; the box wants indexes in its whole
        text.
    */
    @Override
    protected void AddActions(Node node, Item_ item) {
        super.AddActions(node, item);
        if (item instanceof TextBox_) {
            node.addAction(Action.SET_TEXT_SELECTION);
        }
    }

    @Override
    public void DoAction(ActionRequest request) {
        TextBox_ box = GetBox();
        if (box != null && request.action == Action.SET_TEXT_SELECTION
                && request.textSelection != null) {
            int anchor, focus;
            if (IsStructured()) {
                anchor = GetTextIndex(request.textSelection.anchor);
                focus = GetTextIndex(request.textSelection.focus);
            } else {
                MultipleLineText_ value = box.GetMultipleLineText();
                int anchorLine = GetLineIndex(request.textSelection.anchor.node);
                int focusLine = GetLineIndex(request.textSelection.focus.node);
                if (anchorLine < 0 || focusLine < 0) {
                    return;
                }
                anchor = value.CharacterIndexFromLineIndex(anchorLine) + request.textSelection.anchor.characterIndex;
                focus = value.CharacterIndexFromLineIndex(focusLine) + request.textSelection.focus.characterIndex;
            }
            if (anchor < 0 || focus < 0) {
                return;
            }
            box.Select(Math.min(anchor, focus), Math.max(anchor, focus), focus >= anchor);
        } else {
            super.DoAction(request);
        }
    }

    public Node Build() {
        Item_ item = GetItem();
        if(item != null) {
            Rect rect = GetBoundingRectangle();
            boolean documentBox = item instanceof TextBox_ && IsStructured() && document;
            Node builder = new Node(documentBox ? Role.GROUP : GetRole());
            builder.setBounds(rect);
            builder.setLabel(item.GetName());
            builder.setDescription(item.GetDescription());
            if(item instanceof TextBox_) { //technically not compiler guaranteed. You can set the code to anything.
                TextBox_ box = (TextBox_) item;
                MultipleLineText_ value = box.GetMultipleLineText();
                boolean structuredNow = IsStructured();
                if (structuredNow && !value.GetText().equals(layoutText)) {
                    // The text changed without a notice; lay it out again.
                    layoutDirty = true;
                    structuredNow = IsStructured();
                }
                if (structuredNow) {
                    CheckMoved(box);
                    if (layoutDirty) {
                        // A new width: the caret's place below must name the new runs.
                        structuredNow = IsStructured();
                    }
                }
                if (!structuredNow) {
                    CheckLineStarts(value);
                }
                if (Node.hasRichText() && !box.IsEditable()) {
                    builder.setReadOnly();
                }
                if (structuredNow && document) {
                    // A document's box has no text of its own, so no caret (see above).
                    BuildChildren(builder);
                    return builder;
                }
                TextBoxSelection_ selection = box.GetSelection();
                int start = selection.GetStartIndex();
                int end = selection.GetEndIndex();
                if(selection.IsEmpty()) {
                    start = box.GetCaretPosition();
                    end = box.GetCaretPosition();
                }
                TextPosition startPosition, endPosition;
                if (structuredNow) {
                    startPosition = GetPosition(start);
                    endPosition = GetPosition(end);
                    Part caretRun = GetPart(startPosition.node);
                    Log("caret", "box caret " + box.GetCaretPosition() + ", selection " + start + " to " + end
                        + ", sent as part " + (caretRun == null ? "?" : caretRun.index + " (text " + caretRun.start + " to " + caretRun.end
                        + ", drawn line " + caretRun.line + ")") + " character " + startPosition.characterIndex
                        + ", box " + Describe(rect));
                } else {
                    int startLineIndex = value.LineIndexFromCharacterIndex(start);
                    int startIndexInLine = start - value.CharacterIndexFromLineIndex(startLineIndex);
                    startPosition = new TextPosition(GetLineID(startLineIndex), startIndexInLine);
                    int endLineIndex = value.LineIndexFromCharacterIndex(end);
                    int endIndexInLine = end - value.CharacterIndexFromLineIndex(endLineIndex);
                    endPosition = new TextPosition(GetLineID(endLineIndex), endIndexInLine);
                }
                TextPosition anchor, focus;
                if (selection.IsEmpty() || selection.IsCaretAtEnd()) {
                    anchor = startPosition;
                    focus = endPosition;
                } else {
                    anchor = endPosition;
                    focus = startPosition;
                }
                builder.setTextSelection(new TextSelection(anchor, focus));
            }
            BuildChildren(builder);
            return builder;
        }
        return null;
    }

    /*
        A structured box holds only its top parts; the rest are under them.
        A plain box holds its lines.
    */
    @Override
    protected void BuildChildren(Node builder) {
        if (!IsStructured()) {
            super.BuildChildren(builder);
            return;
        }
        for (Part part : topParts) {
            builder.addChild(GetPartID(part));
        }
        for (ItemKit child : GetChildrenCopy()) {
            builder.addChild(child.GetNodeID());
        }
    }

    /*
        Sends again the lines from the first one that starts somewhere else
        than when the box was last built (word wrapping after a resize).
    */
    private void CheckLineStarts(MultipleLineText_ value) {
        int count = value.GetLineCount();
        int[] starts = new int[count];
        for (int i = 0; i < count; i++) {
            starts[i] = value.CharacterIndexFromLineIndex(i);
        }
        if (sentLineStarts != null) {
            int shared = Math.min(sentLineStarts.length, count);
            int first = 0;
            while (first < shared && sentLineStarts[first] == starts[first]) {
                first = first + 1;
            }
            if (first < shared || sentLineStarts.length != count) {
                // The line before the first that moved can lose or gain words too.
                MarkLinesDirty(Math.max(0, first - 1));
            }
        }
        sentLineStarts = starts;
    }

    public void MarkLineDirty(int index) {
        layoutDirty = true;
        TextBox_ box = GetBox();
        if (box != null && box.IsWordWrapping()) {
            // An edit can move words onto the line before and the lines after.
            MarkLinesDirty(Math.max(0, index - 1));
            return;
        }
        if (dirtyLinesStart == -1 || (dirtyLinesEnd != -1 && (index + 1) > dirtyLinesEnd)) {
            dirtyLinesEnd = index + 1;
        }
        if (dirtyLinesStart == -1 || index < dirtyLinesStart) {
            dirtyLinesStart = index;
        }
    }

    public void MarkLinesDirty(int start) {
        layoutDirty = true;
        if (dirtyLinesStart == -1 || start < dirtyLinesStart) {
            dirtyLinesStart = start;
        }
        dirtyLinesEnd = -1;
    }

    /*
        Sends every part again, with its new place, when the box or its
        text moved since the parts were last sent (scrolling), and lays
        them out again when the box's width changed, as its lines wrap
        anew (GetDrawnLineStarts).
    */
    private void CheckMoved(TextBox_ box) {
        double width = box.GetWidth();
        if (width != laidOutWidth) {
            laidOutWidth = width;
            layoutDirty = true;
        }
        double x = box.GetScreenX();
        double y = box.GetScreenY();
        double firstLineY = box.GetCharacterY(0);
        if (x != sentBoxX || y != sentBoxY || firstLineY != sentFirstLineY) {
            Log("moved", "box at (" + Math.round(x) + ", " + Math.round(y) + "), first line y " + Math.round(firstLineY)
                + " (was " + Math.round(sentFirstLineY) + "); every part sent again");
            sentBoxX = x;
            sentBoxY = y;
            sentFirstLineY = firstLineY;
            sendAll = true;
        }
    }

    /*
        In a document, the focus goes to the part VoiceOver stops on that
        holds the caret (a label, heading, link, picture, list item and so
        on), so VoiceOver follows a click or the arrow keys there; a
        document's box has no caret of its own. Only parts already sent are
        named: AccessKit stops the app over a focus that isn't in its tree.
        This is asked again after each update is built (MacAccessibility).
    */
    @Override
    public NodeId GetFocusTarget() {
        TextBox_ box = GetBox();
        if (box == null || !structured || !document || layoutDirty || sendAll) {
            return GetNodeID();
        }
        Part stop = FindStop(topParts, box.GetCaretPosition());
        return stop == null ? GetNodeID() : GetPartID(stop);
    }

    /*
        The deepest part VoiceOver stops on that holds a text index, or null
        if the index is in runs no label holds (spaces between blocks).
        Paragraphs and styles are passed through, as AccessKit leaves them
        out of the tree.
    */
    private Part FindStop(ArrayList<Part> list, int index) {
        int length = layoutText.length();
        for (Part part : list) {
            boolean inside = (index >= part.start && index < part.end)
                || (index == length && part.end == length && index >= part.start);
            if (!inside) {
                continue;
            }
            if (IsRun(part)) {
                return null;
            }
            if (part.label || ReadsOwnText(part.range)) {
                return part;
            }
            Part inner = FindStop(part.children, index);
            if (inner != null || IsLeftOut(part.range)) {
                return inner;
            }
            return part;
        }
        return null;
    }

    /* The box's accessible structure changed (TextBox:NotifyStructureChanged). */
    public void MarkStructureDirty() {
        layoutDirty = true;
    }

    @Override
    public Iterable<NodeId> GetInternalChildren() {
        if (IsStructured()) {
            return GetAllPartIDs();
        }
        ArrayList<NodeId> result = new ArrayList<NodeId>();
        TextBox_ box = GetBox();
        if (box == null) {
            return result;
        }
        MultipleLineText_ value = box.GetMultipleLineText();
        int lineCount = value.GetLineCount();
        for (int i = 0; i < lineCount; i++) {
            result.add(GetLineID(i));
        }
        return result;
    }

    private ArrayList<NodeId> GetAllPartIDs() {
        ArrayList<NodeId> result = new ArrayList<NodeId>();
        for (Part part : parts) {
            result.add(GetPartID(part));
        }
        return result;
    }

    @Override
    public Iterable<NodeId> GetDirtyInternalChildren() {
        if (IsStructured()) {
            if (sendAll) {
                UpdateCaretLabel();
                return GetAllPartIDs();
            }
            if (!document) {
                return Collections.emptySet();
            }
            // The labels the caret left and moved to, or moved inside.
            Part before = caretLabel;
            int startBefore = sentCaretStart;
            int endBefore = sentCaretEnd;
            UpdateCaretLabel();
            ArrayList<NodeId> result = new ArrayList<NodeId>();
            if (before != caretLabel || startBefore != sentCaretStart || endBefore != sentCaretEnd) {
                if (before != null && before.index < parts.size() && parts.get(before.index) == before) {
                    result.add(GetPartID(before));
                }
                if (caretLabel != null && caretLabel != before) {
                    result.add(GetPartID(caretLabel));
                }
            }
            return result;
        }
        TextBox_ box = GetBox();
        if (dirtyLinesStart == -1 || box == null) {
            return Collections.emptySet();
        }
        MultipleLineText_ value = box.GetMultipleLineText();
        int start = dirtyLinesStart;
        int end = dirtyLinesEnd;
        if (end == -1 || end > value.GetLineCount()) {
            end = value.GetLineCount();
        }
        ArrayList<NodeId> result = new ArrayList<NodeId>();
        for (int i = start; i < end; i++) {
            result.add(GetLineID(i));
        }
        return result;
    }

    @Override
    public void ClearDirtyInternalChildren() {
        dirtyLinesStart = -1;
        dirtyLinesEnd = -1;
        sendAll = false;
    }

    @Override
    public Node BuildInternalChild(NodeId id) {
        TextBox_ box = GetBox();
        if (box == null) {
            return null;
        }
        if (IsStructured()) {
            Part part = GetPart(id);
            if (part == null) {
                throw new IllegalArgumentException("unexpected child ID");
            }
            return BuildPart(box, part);
        }
        int lineIndex = GetLineIndex(id);
        if (lineIndex < 0) {
            throw new IllegalArgumentException("unexpected child ID");
        }
        MultipleLineText_ value = box.GetMultipleLineText();
        MultipleLineText_ line = value.GetLine(lineIndex);
        String s = line.GetText();
        if ((lineIndex + 1) == value.GetLineCount()) {
            if (s.endsWith("\r\n")) {
                s = s.substring(0, s.length() - 2);
            } else if (s.endsWith("\r") || s.endsWith("\n")) {
                s = s.substring(0, s.length() - 1);
            }
        } else if (!box.IsWordWrapping() && !s.endsWith("\r") && !s.endsWith("\n")) {
            /*
                Without word wrapping every line but the last ends with the
                separator. With it, a wrapped line ends without one and the
                next line continues the same paragraph, so nothing is added.
            */
            s += value.GetLineSeparator();
        }
        return BuildLineBase(lineIndex, s);
    }

    @Override
    boolean IsBeginningOfToken(int lineIndex, int indexInLine) {
        TextBox_ box = (TextBox_)GetItem();
        MultipleLineText_ value = box.GetMultipleLineText();
        int i = value.CharacterIndexFromLineIndex(lineIndex) + indexInLine;
        return box.IsBeginningOfToken(i);
    }

    /*
        Clears the heading flags this box set, when it stops being
        structured or leaves the tree.
    */
    public void ForgetHeadings() {
        for (Long id : headingsSent) {
            MacAccessibilityExtras.remove(new NodeId(id));
        }
        headingsSent.clear();
    }

    // ------------------------------------------------------------ Layout

    /*
        Builds the parts from the box's text and its structure. Ranges come
        by where they start, outer before inner; a range that starts inside
        another but ends past it is split at that end. Text runs fill the
        rest, split at the ends of lines.
    */
    private void Layout(TextBox_ box, TextStructure_ structure) {
        MultipleLineText_ value = box.GetMultipleLineText();
        String text = value.GetText();
        int length = text.length();
        int[] lineStarts = GetDrawnLineStarts(box, length);
        int lineCount = lineStarts.length;
        layoutText = text;
        layoutLineStarts = lineStarts;

        Part root = new Part(null, 0, length);
        int size = structure.GetSize();
        for (int i = 0; i < size; i++) {
            TextRange_ range = structure.Get(i);
            if (range == null) {
                continue;
            }
            int start = Math.max(0, range.GetStart());
            int end = Math.min(length, range.GetEnd());
            if (start < end) {
                Insert(root, range, start, end);
            }
        }
        Fill(root);
        // An empty last line still needs a run, for the caret to be on.
        if (lineStarts[lineCount - 1] == length) {
            Part empty = new Part(null, length, length);
            empty.line = lineCount - 1;
            root.children.add(empty);
        }
        if (document) {
            WrapText(root);
        }

        parts = new ArrayList<Part>();
        runs = new ArrayList<Part>();
        Number(root);
        topParts = root.children;

        for (int i = 1; i < runs.size(); i++) {
            Part before = runs.get(i - 1);
            Part after = runs.get(i);
            if (before.line == after.line && before.end == after.start && before.owner == after.owner) {
                before.nextOnLine = after;
                after.previousOnLine = before;
            }
        }

        // Parts that were headings and aren't any more lose the flag.
        HashSet<Long> headingsNow = new HashSet<Long>();
        for (Part part : parts) {
            if (part.range != null && part.range.GetKind() == part.range.Get_Libraries_Interface_Controls_TextRange__HEADING_()) {
                headingsNow.add(GetPartID(part).value);
            }
        }
        for (Long id : headingsSent) {
            if (!headingsNow.contains(id)) {
                MacAccessibilityExtras.remove(new NodeId(id));
            }
        }
        headingsSent.retainAll(headingsNow);

        layoutDirty = false;
        sendAll = true;

        StringBuilder firstStarts = new StringBuilder();
        for (int i = 0; i < Math.min(12, lineStarts.length); i++) {
            firstStarts.append(i == 0 ? "" : ", ").append(lineStarts[i]);
        }
        Log("layout", length + " characters, " + lineStarts.length + " drawn lines (MultipleLineText has "
            + value.GetLineCount() + "), starts " + firstStarts + (lineStarts.length > 12 ? "..." : "")
            + "; " + runs.size() + " runs, " + parts.size() + " parts, " + (document ? "document" : "text area")
            + ", box width " + Math.round(box.GetWidth()));
    }

    /*
        Where each line starts as the box draws it. A box with a structure
        (a RichTextBox) wraps its own text, and the lines its text knows
        about (MultipleLineText) are its blocks, so AccessKit would take a
        whole paragraph for one line and VoiceOver would read all of it as
        the caret moves. A line is the characters drawn at one height
        (TextBox:GetCharacterY, as AccessibilityManager:IsTextBoxLineStart
        does on Windows). Heights only grow down the text, so each line's
        end is found by doubling a step, then halving, rather than asking
        about every character. The place after the text counts, so a last
        empty line has a start.
    */
    private static int[] GetDrawnLineStarts(TextBox_ box, int length) {
        ArrayList<Integer> starts = new ArrayList<Integer>();
        starts.add(0);
        int start = 0;
        while (start < length) {
            double y = box.GetCharacterY(start);
            // Every place below low is on the line; high is past it, or length + 1.
            int low = start + 1;
            int step = 1;
            int probe = start + 1;
            while (probe <= length && box.GetCharacterY(probe) == y) {
                low = probe + 1;
                step = step * 2;
                probe = start + step;
            }
            int high = Math.min(probe, length + 1);
            while (low < high) {
                int middle = (low + high) >>> 1;
                if (box.GetCharacterY(middle) == y) {
                    low = middle + 1;
                } else {
                    high = middle;
                }
            }
            if (low > length) {
                break;
            }
            starts.add(low);
            start = low;
        }
        int[] result = new int[starts.size()];
        for (int i = 0; i < result.length; i++) {
            result[i] = starts.get(i);
        }
        return result;
    }

    /*
        Puts a range under the deepest part that holds it. Parts under one
        part are in order and don't overlap, so only the last one can hold
        the new range or overlap it.
    */
    private static void Insert(Part node, TextRange_ range, int start, int end) {
        while (start < end) {
            Part last = node.children.isEmpty() ? null : node.children.get(node.children.size() - 1);
            if (last == null || start >= last.end) {
                node.children.add(new Part(range, start, end));
                return;
            }
            if (start >= last.start) {
                int inside = Math.min(end, last.end);
                Insert(last, range, start, inside);
                start = inside;
            } else {
                // Out of order: the part already placed keeps its text.
                start = last.end;
            }
        }
    }

    /* Fills the gaps under a part with text runs, split at the ends of lines. */
    private void Fill(Part node) {
        ArrayList<Part> filled = new ArrayList<Part>();
        int position = node.start;
        for (Part child : node.children) {
            AddRuns(filled, position, child.start);
            Fill(child);
            filled.add(child);
            position = child.end;
        }
        AddRuns(filled, position, node.end);
        node.children = filled;
    }

    private void AddRuns(ArrayList<Part> list, int start, int end) {
        int position = start;
        while (position < end) {
            int line = GetLineOf(position);
            int lineEnd = (line + 1 < layoutLineStarts.length) ? layoutLineStarts[line + 1] : layoutText.length();
            int runEnd = Math.min(end, Math.max(lineEnd, position + 1));
            Part run = new Part(null, position, runEnd);
            run.line = line;
            list.add(run);
            position = runEnd;
        }
    }

    /* The line a text index is on: the last line starting at or before it. */
    private int GetLineOf(int index) {
        int low = 0;
        int high = layoutLineStarts.length - 1;
        while (low < high) {
            int middle = (low + high + 1) / 2;
            if (layoutLineStarts[middle] <= index) {
                low = middle;
            } else {
                high = middle - 1;
            }
        }
        return low;
    }

    /* Numbers the parts in tree order and collects the runs in text order. */
    private void Number(Part node) {
        for (Part child : node.children) {
            child.index = parts.size();
            parts.add(child);
            if (IsRun(child)) {
                runs.add(child);
            } else {
                Number(child);
            }
        }
    }

    /* Whether a part is a text run: not a range's node and not a label. */
    private static boolean IsRun(Part part) {
        return part.range == null && !part.label;
    }

    /*
        Puts the text under a part into labels: each stretch of runs and
        styles (TextOnly) between the parts VoiceOver stops on. A stretch
        that is only spaces and line breaks stays as it is, so VoiceOver
        doesn't stop on it; its runs are still in the tree for the caret.
        Headings and links read their own text, so the runs under them stay
        as they are.
    */
    private void WrapText(Part node) {
        if (node.range != null && ReadsOwnText(node.range)) {
            return;
        }
        ArrayList<Part> wrapped = new ArrayList<Part>();
        ArrayList<Part> stretch = new ArrayList<Part>();
        for (Part child : node.children) {
            if (TextOnly(child)) {
                stretch.add(child);
            } else {
                AddStretch(wrapped, stretch);
                stretch = new ArrayList<Part>();
                WrapText(child);
                wrapped.add(child);
            }
        }
        AddStretch(wrapped, stretch);
        node.children = wrapped;
    }

    private void AddStretch(ArrayList<Part> list, ArrayList<Part> stretch) {
        if (stretch.isEmpty()) {
            return;
        }
        int start = stretch.get(0).start;
        int end = stretch.get(stretch.size() - 1).end;
        if (layoutText.substring(start, end).trim().isEmpty()) {
            list.addAll(stretch);
            return;
        }
        Part label = new Part(null, start, end);
        label.label = true;
        label.children = stretch;
        SetOwner(stretch, label);
        list.add(label);
    }

    /*
        Marks the runs under a label as its own, so runs are linked on a line
        (next and previous on line) only inside one label.
    */
    private static void SetOwner(ArrayList<Part> children, Part label) {
        for (Part child : children) {
            if (IsRun(child)) {
                child.owner = label;
            } else {
                SetOwner(child.children, label);
            }
        }
    }

    /*
        Whether a part is only text: a run, or a style or paragraph with only
        text under it, which AccessKit reads through to its runs.
    */
    private static boolean TextOnly(Part part) {
        if (IsRun(part)) {
            return true;
        }
        if (part.range == null || !IsLeftOut(part.range)) {
            return false;
        }
        for (Part child : part.children) {
            if (!TextOnly(child)) {
                return false;
            }
        }
        return true;
    }

    /* Whether a range reads its own text in a document: headings and links. */
    private static boolean ReadsOwnText(TextRange_ range) {
        int kind = range.GetKind();
        return kind == range.Get_Libraries_Interface_Controls_TextRange__HEADING_()
            || kind == range.Get_Libraries_Interface_Controls_TextRange__LINK_();
    }

    /*
        Whether a range is left out of a document's tree, its text read with
        the text around it: paragraphs, styles, inline code and languages.
    */
    private static boolean IsLeftOut(TextRange_ range) {
        int kind = range.GetKind();
        return kind == range.Get_Libraries_Interface_Controls_TextRange__PARAGRAPH_()
            || kind == range.Get_Libraries_Interface_Controls_TextRange__STRONG_()
            || kind == range.Get_Libraries_Interface_Controls_TextRange__EMPHASIS_()
            || kind == range.Get_Libraries_Interface_Controls_TextRange__UNDERLINE_()
            || kind == range.Get_Libraries_Interface_Controls_TextRange__STRIKE_THROUGH_()
            || kind == range.Get_Libraries_Interface_Controls_TextRange__SUPERSCRIPT_()
            || kind == range.Get_Libraries_Interface_Controls_TextRange__SUBSCRIPT_()
            || kind == range.Get_Libraries_Interface_Controls_TextRange__CODE_()
            || kind == range.Get_Libraries_Interface_Controls_TextRange__LANGUAGE_();
    }

    // ------------------------------------------------------------ Positions

    /*
        The run and character for a text index: the run that starts at the
        index, or else the one the index is in or at the end of. Characters
        are counted as the runs count them (a CRLF pair is one).
    */
    private TextPosition GetPosition(int index) {
        if (runs.isEmpty()) {
            return new TextPosition(GetNodeID(), 0);
        }
        int low = 0;
        int high = runs.size() - 1;
        while (low < high) {
            int middle = (low + high + 1) / 2;
            if (runs.get(middle).start <= index) {
                low = middle;
            } else {
                high = middle - 1;
            }
        }
        Part run = runs.get(low);
        String s = layoutText.substring(run.start, run.end);
        int stop = Math.max(0, Math.min(index, run.end) - run.start);
        int count = 0;
        int i = 0;
        while (i < stop) {
            i = NextCharacter(s, i);
            count = count + 1;
        }
        return new TextPosition(GetPartID(run), count);
    }

    /* The text index of a run and character, or -1 if it isn't one of this box's runs. */
    private int GetTextIndex(TextPosition position) {
        Part run = GetPart(position.node);
        if (run == null || !IsRun(run)) {
            return -1;
        }
        String s = layoutText.substring(run.start, run.end);
        int i = 0;
        int count = 0;
        while (count < position.characterIndex && i < s.length()) {
            i = NextCharacter(s, i);
            count = count + 1;
        }
        return run.start + i;
    }

    // ------------------------------------------------------------ Nodes

    private Node BuildPart(TextBox_ box, Part part) {
        if (part.label) {
            return BuildLabel(box, part);
        }
        if (part.range == null) {
            return BuildRun(box, part);
        }
        TextRange_ range = part.range;
        int kind = range.GetKind();
        NodeId id = GetPartID(part);
        Node node;
        boolean heading = false;
        // In a document, paragraphs and styles are left out of the tree (IsLeftOut).
        boolean leftOut = document && IsLeftOut(range);
        if (kind == range.Get_Libraries_Interface_Controls_TextRange__HEADING_()) {
            node = NewNode(leftOut, Role.HEADING);
            if (range.GetLevel() > 0) {
                node.setLevel(range.GetLevel());
            }
            heading = true;
        } else if (kind == range.Get_Libraries_Interface_Controls_TextRange__PARAGRAPH_()) {
            node = NewNode(leftOut, Role.PARAGRAPH);
        } else if (kind == range.Get_Libraries_Interface_Controls_TextRange__QUOTE_()) {
            node = NewNode(leftOut, Role.BLOCKQUOTE);
        } else if (kind == range.Get_Libraries_Interface_Controls_TextRange__CODE_BLOCK_()
                || kind == range.Get_Libraries_Interface_Controls_TextRange__CODE_()) {
            node = NewNode(leftOut, Role.CODE);
        } else if (kind == range.Get_Libraries_Interface_Controls_TextRange__LIST_()) {
            node = NewNode(leftOut, Role.LIST);
            node.setListStyle(range.IsOrdered() ? Node.LIST_STYLE_NUMERIC : Node.LIST_STYLE_DISC);
        } else if (kind == range.Get_Libraries_Interface_Controls_TextRange__LIST_ITEM_()) {
            node = NewNode(leftOut, Role.LIST_ITEM);
        } else if (kind == range.Get_Libraries_Interface_Controls_TextRange__LINK_()) {
            node = NewNode(leftOut, Role.LINK);
            String address = range.GetAddress();
            if (address != null && !address.isEmpty()) {
                node.setUrl(address);
            }
        } else if (kind == range.Get_Libraries_Interface_Controls_TextRange__STRONG_()) {
            node = NewNode(leftOut, Role.STRONG);
            node.setFontWeight(BOLD_WEIGHT);
        } else if (kind == range.Get_Libraries_Interface_Controls_TextRange__EMPHASIS_()) {
            node = NewNode(leftOut, Role.EMPHASIS);
            node.setItalic();
        } else if (kind == range.Get_Libraries_Interface_Controls_TextRange__UNDERLINE_()) {
            node = NewNode(leftOut, Role.GENERIC_CONTAINER);
            node.setUnderline();
        } else if (kind == range.Get_Libraries_Interface_Controls_TextRange__STRIKE_THROUGH_()) {
            node = NewNode(leftOut, Role.GENERIC_CONTAINER);
            node.setStrikethrough();
        } else if (kind == range.Get_Libraries_Interface_Controls_TextRange__SUPERSCRIPT_()) {
            node = NewNode(leftOut, Role.GENERIC_CONTAINER);
            node.setVerticalOffset(Node.VERTICAL_OFFSET_SUPERSCRIPT);
        } else if (kind == range.Get_Libraries_Interface_Controls_TextRange__SUBSCRIPT_()) {
            node = NewNode(leftOut, Role.GENERIC_CONTAINER);
            node.setVerticalOffset(Node.VERTICAL_OFFSET_SUBSCRIPT);
        } else if (kind == range.Get_Libraries_Interface_Controls_TextRange__PICTURE_()) {
            /*
                A picture is one character of the text (the object
                replacement character), in a run under the image, so
                positions still count it. Its description is its label.
            */
            node = NewNode(leftOut, Role.IMAGE);
            String description = range.GetDescription();
            if (description != null && !description.isEmpty()) {
                node.setLabel(description);
            }
        } else if (kind == range.Get_Libraries_Interface_Controls_TextRange__TABLE_()) {
            node = NewNode(leftOut, Role.TABLE);
            int[] counts = new int[2];
            CountCells(part, counts);
            if (counts[0] > 0) {
                node.setRowCount(counts[0]);
            }
            if (counts[1] > 0) {
                node.setColumnCount(counts[1]);
            }
        } else if (kind == range.Get_Libraries_Interface_Controls_TextRange__ROW_()) {
            node = NewNode(leftOut, Role.ROW);
            if (range.GetRow() >= 0) {
                node.setRowIndex(range.GetRow());
            }
        } else if (kind == range.Get_Libraries_Interface_Controls_TextRange__CELL_()
                || kind == range.Get_Libraries_Interface_Controls_TextRange__HEADER_CELL_()) {
            boolean header = kind == range.Get_Libraries_Interface_Controls_TextRange__HEADER_CELL_();
            node = new Node(header ? Role.COLUMN_HEADER : Role.CELL);
            if (range.GetRow() >= 0) {
                node.setRowIndex(range.GetRow());
            }
            if (range.GetColumn() >= 0) {
                node.setColumnIndex(range.GetColumn());
            }
        } else {
            // LANGUAGE, and any kind added later: a group with no role of its own.
            node = NewNode(leftOut, Role.GENERIC_CONTAINER);
        }
        String language = range.GetLanguage();
        if (language != null && !language.isEmpty()) {
            node.setLanguage(language);
        }

        // leftOut is only ever true in a document.
        if (!leftOut) {
            Rect bounds = GetTextBounds(box, part.start, part.end);
            if (bounds != null) {
                node.setBounds(bounds);
            }
            AddMoveActions(node);
        }
        if (ReadsOwnText(range)) {
            // As LabelKit's headings: the text is the title, the level the value.
            node.setLabel(GetReadableText(part));
            if (heading) {
                node.setNumericValue(Math.max(1, range.GetLevel()));
            }
        }

        if (heading) {
            MacAccessibilityExtras.setInfo(id, MacAccessibilityExtras.HEADING, Math.max(1, range.GetLevel()), -1, -1, 0, null);
            headingsSent.add(id.value);
        }

        for (Part child : part.children) {
            node.addChild(GetPartID(child));
        }
        return node;
    }

    /*
        A node with a role, or one AccessKit leaves out of the tree when the
        part is left out; its styles stay on it, and the runs under it
        inherit them.
    */
    private static Node NewNode(boolean leftOut, Role role) {
        return new Node(leftOut ? Role.GENERIC_CONTAINER : role);
    }

    /*
        The actions VoiceOver uses to go to a part, such as a heading chosen
        from the rotor: focus and scroll into view (DoInternalChildAction).
    */
    private static void AddMoveActions(Node node) {
        node.addAction(Action.FOCUS);
        node.addAction(Action.SCROLL_INTO_VIEW);
    }

    /*
        Goes to a part VoiceOver chose (a heading from the rotor, say): the
        box takes the focus and the caret moves to the part's start, which
        scrolls the box to show it, and the focus then goes to the part
        (GetFocusTarget). A caret already in the part stays: VoiceOver also
        asks the parts around the focus to scroll into view, such as the
        table around a cell the caret moved to, and moving the caret to the
        table's start would undo the move.
    */
    @Override
    public void DoInternalChildAction(ActionRequest request) {
        TextBox_ box = GetBox();
        if (box == null || !structured
                || (request.action != Action.FOCUS && request.action != Action.SCROLL_INTO_VIEW)) {
            Log("action", (request.action == null ? "unknown action" : request.action.toString()) + " on a part, not handled"
                + (structured ? "" : " (the box isn't structured)"));
            return;
        }
        Part part = GetPart(request.target);
        if (part == null) {
            Log("action", request.action + " on an id that is no part now: " + Long.toUnsignedString(request.target.value));
            return;
        }
        boolean wasFocused = box.IsFocused();
        if (!box.IsFocused() && box.IsFocusable()) {
            box.Focus();
        }
        int caret = box.GetCaretPosition();
        String kind = part.label ? "label" : part.range == null ? "run" : "range kind " + part.range.GetKind();
        if (caret >= part.start && caret <= part.end) {
            Log("action", request.action + " on part " + part.index + " (" + kind + ", text " + part.start + " to " + part.end
                + "): caret " + caret + " already inside, not moved; box focused before: " + wasFocused);
            return;
        }
        box.SetCaretPosition(part.start);
        Log("action", request.action + " on part " + part.index + " (" + kind + ", text " + part.start + " to " + part.end
            + "): caret moved from " + caret + " to " + box.GetCaretPosition() + "; box focused before: " + wasFocused
            + ", now: " + box.IsFocused());
    }

    /*
        Works out which label holds the caret while the box has the focus,
        and the selection inside it (UpdateCaretLabel's fields).
    */
    private void UpdateCaretLabel() {
        TextBox_ box = GetBox();
        caretLabel = null;
        sentCaretStart = -1;
        sentCaretEnd = -1;
        if (box == null || !document || !box.IsFocused()) {
            return;
        }
        int caret = box.GetCaretPosition();
        Part stop = FindStop(topParts, caret);
        if (stop == null || !stop.label) {
            return;
        }
        TextBoxSelection_ selection = box.GetSelection();
        int start = caret;
        int end = caret;
        if (!selection.IsEmpty()) {
            start = selection.GetStartIndex();
            end = selection.GetEndIndex();
        }
        caretLabel = stop;
        sentCaretStart = Math.max(stop.start, Math.min(stop.end, start));
        sentCaretEnd = Math.max(stop.start, Math.min(stop.end, end));
    }

    /* The runs under a label, in text order, through the styles in it. */
    private static void CollectRuns(Part part, ArrayList<Part> found) {
        for (Part child : part.children) {
            if (IsRun(child)) {
                found.add(child);
            } else {
                CollectRuns(child, found);
            }
        }
    }

    /*
        The run and character in a label for a text index: the run the index
        is in, or the end of the run it ends at (the label's own end).
    */
    private TextPosition GetPositionIn(Part label, int index) {
        ArrayList<Part> labelRuns = new ArrayList<Part>();
        CollectRuns(label, labelRuns);
        if (labelRuns.isEmpty()) {
            return null;
        }
        Part run = labelRuns.get(labelRuns.size() - 1);
        for (Part candidate : labelRuns) {
            if (index >= candidate.start && index < candidate.end) {
                run = candidate;
                break;
            }
        }
        String s = layoutText.substring(run.start, run.end);
        int stop = Math.max(0, Math.min(index, run.end) - run.start);
        int count = 0;
        int i = 0;
        while (i < stop) {
            i = NextCharacter(s, i);
            count = count + 1;
        }
        return new TextPosition(GetPartID(run), count);
    }

    /* A label: the text of the runs and styles under it, as static text. */
    private Node BuildLabel(TextBox_ box, Part part) {
        Node node = new Node(Role.LABEL);
        if (part == caretLabel) {
            TextPosition start = GetPositionIn(part, sentCaretStart);
            TextPosition end = GetPositionIn(part, sentCaretEnd);
            if (start != null && end != null) {
                TextBoxSelection_ selection = box.GetSelection();
                boolean backward = !selection.IsEmpty() && !selection.IsCaretAtEnd();
                node.setTextSelection(backward ? new TextSelection(end, start) : new TextSelection(start, end));
            }
        }
        Rect bounds = GetTextBounds(box, part.start, part.end);
        if (bounds != null) {
            node.setBounds(bounds);
        }
        AddMoveActions(node);
        for (Part child : part.children) {
            node.addChild(GetPartID(child));
        }
        return node;
    }

    /*
        A part's text without line breaks at its ends or the characters that
        stand for pictures.
    */
    private String GetReadableText(Part part) {
        String s = layoutText.substring(part.start, part.end);
        return s.replace(OBJECT_REPLACEMENT, " ").trim();
    }

    /*
        Where a range of the box's text is on screen, in the window's pixels
        from the top left, as GetBoundingRectangle gives the box's. The box
        measures the text (TextBox:GetTextBoundingBox) in global coordinates,
        which differ from screen coordinates by as much as the box's do.
        Returns null when there is no display or nothing to measure.
    */
    private Rect GetTextBounds(TextBox_ box, int start, int end) {
        DesktopDisplay_ display = (DesktopDisplay_) GameStateManager.display;
        if (display == null || end <= start) {
            return null;
        }
        Rectangle_ rectangle = box.GetTextBoundingBox(start, end - 1);
        if (rectangle == null || rectangle.GetWidth() <= 0 || rectangle.GetHeight() <= 0) {
            return null;
        }
        double x = rectangle.GetX() - box.GetGlobalX() + box.GetScreenX();
        double y = rectangle.GetY() - box.GetGlobalY() + box.GetScreenY();
        double windowHeight = display.GetHeight();
        Rect text = new Rect(x, windowHeight - y - rectangle.GetHeight(), x + rectangle.GetWidth(), windowHeight - y);
        return ClipToBox(text, GetBoundingRectangle());
    }

    /*
        Whether any of a rectangle shows in the box (ClipToBox gives a part
        wholly out of view its own place, outside the box).
    */
    private boolean IsShown(Rect rect) {
        Rect box = GetBoundingRectangle();
        return rect.y1 > box.y0 && rect.y0 < box.y1;
    }

    /*
        Sets where each character of a run starts and how wide it is, from
        the run's left edge. AccessKit gives VoiceOver the place of a piece
        of text only from these (accesskit_consumer text.rs,
        Range::bounding_boxes): with bounds alone, VoiceOver draws no
        cursor around the line it reads. Characters are counted as
        BuildTextRun counts them. A character's width runs to the next
        one's start; the last one's to the next run's start on the line,
        or else to the run's right edge. Measuring every character takes
        time, so only runs that show get them (IsShown), and scrolling sends
        every part again (CheckMoved). Returns what was set, for the log.
    */
    private String SetCharacterMetrics(TextBox_ box, Part run, String s, Rect bounds, Node node) {
        ArrayList<Integer> starts = new ArrayList<Integer>();
        int i = 0;
        while (i < s.length()) {
            starts.add(i);
            i = NextCharacter(s, i);
        }
        int count = starts.size();
        if (count == 0) {
            return "no characters";
        }
        double left = box.GetCharacterX(run.start);
        float[] positions = new float[count];
        float[] widths = new float[count];
        for (int k = 0; k < count; k++) {
            positions[k] = (float) (box.GetCharacterX(run.start + starts.get(k)) - left);
        }
        double width = bounds.x1 - bounds.x0;
        double end = run.nextOnLine != null ? box.GetCharacterX(run.end) - left : width;
        for (int k = 0; k < count; k++) {
            double next = k + 1 < count ? positions[k + 1] : end;
            widths[k] = (float) Math.max(0, next - positions[k]);
        }
        node.setCharacterPositions(positions);
        node.setCharacterWidths(widths);
        return count + " characters, last at " + Math.round(positions[count - 1]) + " wide " + Math.round(widths[count - 1]);
    }

    /*
        The part of a rectangle the box shows, so VoiceOver's cursor never
        reaches past the box (a table running off its bottom). A rectangle
        the box doesn't show at all, scrolled out of view, keeps its place,
        so VoiceOver can tell it is out of view and ask to scroll to it.
        Rectangles are from the top left (y0 above y1).
    */
    private static Rect ClipToBox(Rect text, Rect box) {
        double x0 = Math.max(text.x0, box.x0);
        double x1 = Math.min(text.x1, box.x1);
        if (x1 <= x0) {
            x0 = Math.min(Math.max(text.x0, box.x0), box.x1);
            x1 = x0;
        }
        double y0 = Math.max(text.y0, box.y0);
        double y1 = Math.min(text.y1, box.y1);
        if (y1 <= y0) {
            // Wholly above or below what shows.
            return text;
        }
        return new Rect(x0, y0, x1, y1);
    }

    /*
        The rows and columns of a table: one more than the largest row and
        column of the parts in it.
    */
    private static void CountCells(Part part, int[] counts) {
        for (Part child : part.children) {
            if (child.range != null) {
                int row = child.range.GetRow();
                int column = child.range.GetColumn();
                if (row + 1 > counts[0]) {
                    counts[0] = row + 1;
                }
                if (column + 1 > counts[1]) {
                    counts[1] = column + 1;
                }
                CountCells(child, counts);
            }
        }
    }

    /*
        A run's first character starts a word at the start of a line, or
        where the box says a word starts; a run that begins inside a word
        (a style that changes mid-word) doesn't start one.
    */
    private Node BuildRun(TextBox_ box, Part run) {
        final int start = run.start;
        String s = layoutText.substring(run.start, run.end);
        boolean lineStart = run.start == layoutLineStarts[run.line];
        boolean firstStartsWord = lineStart || (s.length() > 0 && box.IsBeginningOfToken(start));
        Node node = BuildTextRun(s, firstStartsWord, i -> box.IsBeginningOfToken(start + i));
        // Its place, for VoiceOver's cursor on the line or text it reads.
        Rect bounds = GetTextBounds(box, run.start, run.end);
        String metrics = "no metrics";
        if (bounds != null) {
            node.setBounds(bounds);
            if (IsShown(bounds)) {
                metrics = SetCharacterMetrics(box, run, s, bounds, node);
            }
        }
        String shown = s.length() > 30 ? s.substring(0, 30) + "..." : s;
        Log("run", "part " + run.index + ", text " + run.start + " to " + run.end + ", drawn line " + run.line
            + ", " + Describe(bounds) + ", " + metrics + ", next on line " + (run.nextOnLine == null ? "none" : run.nextOnLine.index)
            + ", [" + shown.replace("\n", "\\n") + "]");
        if (run.nextOnLine != null) {
            node.setNextOnLine(GetPartID(run.nextOnLine));
        }
        if (run.previousOnLine != null) {
            node.setPreviousOnLine(GetPartID(run.previousOnLine));
        }
        return node;
    }
}
