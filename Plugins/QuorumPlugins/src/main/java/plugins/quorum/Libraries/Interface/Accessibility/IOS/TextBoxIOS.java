package plugins.quorum.Libraries.Interface.Accessibility.IOS;

import org.robovm.apple.coregraphics.*;
import org.robovm.apple.foundation.*;
import org.robovm.apple.uikit.*;
import org.robovm.objc.annotation.NotImplemented;
import org.robovm.rt.bro.annotation.ByVal;
import org.robovm.rt.bro.annotation.MachineSizedSInt;
import plugins.quorum.Libraries.Game.GameStateManager;
import plugins.quorum.Libraries.Game.IOSInput;
import quorum.Libraries.Interface.Controls.TextBox_;

/*
    A text box to VoiceOver: one element whose value is the box's text. It
    also takes UIKit's text input role (UITextInput), so VoiceOver knows
    where the caret and selection are, hears about edits and caret moves,
    and can move by character, word and line inside the text. The text is
    always read from the box itself; nothing is copied.

    Positions are character indexes (TextOffsetPosition), ranges pairs of
    them (TextOffsetRange). The optional parts of UITextInput (dictation,
    marked text styling, edit menus and so on) are left unimplemented, so
    UIKit doesn't call them.
 */
public class TextBoxIOS extends TextAdjust implements UITextInput {
    public boolean isAccessibilityElement() {
        return true;
    }
    public TextBoxIOS(UIAccessibilityContainer container)
    {
        super(container);
    }

    public void Initialize(TextBox_ box) {
        // Use UIAccessibilityTraits.None instead of SearchField to ensure activate() is called
        // when VoiceOver is disabled. SearchField trait doesn't trigger activate() on tap
        // when the screen reader is off, but None does (matching behavior of other UI Elements).
        UIAccessibilityTraits traits = UIAccessibilityTraits.None;
        this.setAccessibilityTraits(traits);
        super.Initialize(box);
    }

    public void Focus() {
        IOSInput input = ((quorum.Libraries.Game.IOSInput) GameStateManager.input).plugin_;
        input.setFocusedTextAdjust(this);
        input.setOnscreenKeyboardVisible(true);
    }

    public void FocusLost() {
        IOSInput input = ((quorum.Libraries.Game.IOSInput) GameStateManager.input).plugin_;
        input.setFocusedTextAdjust(null);
        input.setOnscreenKeyboardVisible(false);
    }

    /**
     * Called by iOS when the accessibility element is activated (tapped) while VoiceOver is disabled.
     * When VoiceOver is enabled, iOS uses didBecomeFocused() instead. This method ensures the keyboard
     * appears when users tap on text boxes without VoiceOver enabled.
     */
    @Override
    public boolean activate() {
        Focus();
        return true;
    }

    public TextBox_ GetTextBox() {
        TextBox_ box = (TextBox_) GetItem();
        return box;
    }

    @Override
    public void Insert(String string) {
        GetTextBox().Insert(string);
    }

    @Override
    public void DeleteBackward() {
        GetTextBox().DeleteBackward();
    }

    public String GetText() {
        return GetTextBox().GetText();
    }

    private UITextInputDelegate inputDelegate = null;
    private TextBoxTokenizer tokenizer = null;

    private int Length() {
        String text = GetText();
        return text == null ? 0 : text.length();
    }

    private int Clamp(long index) {
        return (int) Math.max(0, Math.min(index, Length()));
    }

    /*
        The box's selection, or its caret at both ends when nothing is
        selected.
     */
    private TextOffsetRange Selection() {
        TextBox_ box = GetTextBox();
        int caret = box.GetCaretPosition();
        quorum.Libraries.Interface.Selections.TextBoxSelection_ selection = box.GetSelection();
        if (selection != null && selection.GetStartIndex() != selection.GetEndIndex()) {
            return new TextOffsetRange(Clamp(selection.GetStartIndex()), Clamp(selection.GetEndIndex()));
        }
        return new TextOffsetRange(Clamp(caret), Clamp(caret));
    }

    /*
        Tells UIKit, and so VoiceOver, that the caret or selection moved
        (IOSAccessibility.TextSelectionChanged).
     */
    public void SelectionChanged() {
        if (inputDelegate != null) {
            inputDelegate.selectionWillChange(this);
            inputDelegate.selectionDidChange(this);
        }
    }

    /*
        Tells UIKit, and so VoiceOver, that the text changed
        (IOSAccessibility.TextChanged).
     */
    public void TextChanged() {
        if (inputDelegate != null) {
            inputDelegate.textWillChange(this);
            inputDelegate.textDidChange(this);
        }
    }

    // UIKeyInput: typing reaches the box through IOSInput's hidden text
    // field; these do the same if UIKit sends keys here.
    @Override
    public boolean hasText() {
        return Length() > 0;
    }

    @Override
    public void insertText(String text) {
        Insert(text);
    }

    @Override
    public void deleteBackward() {
        DeleteBackward();
    }

    @Override
    public UITextRange getSelectedTextRange() {
        return Selection();
    }

    @Override
    public void setSelectedTextRange(UITextRange range) {
        if (range == null) {
            return;
        }
        int start = Clamp(TextOffsetRange.StartOf(range));
        int end = Clamp(TextOffsetRange.EndOf(range));
        if (start == end) {
            GetTextBox().SetCaretPosition(start);
        } else {
            GetTextBox().Select(start, end);
        }
    }

    // No marked (composing) text: typing arrives whole from the hidden field.
    @Override
    public UITextRange getMarkedTextRange() {
        return null;
    }

    @Override
    public UITextInputTextStyle getMarkedTextStyle() {
        return null;
    }

    @Override
    public void setMarkedTextStyle(UITextInputTextStyle style) {
    }

    @Override
    public UITextPosition getBeginningOfDocument() {
        return new TextOffsetPosition(0);
    }

    @Override
    public UITextPosition getEndOfDocument() {
        return new TextOffsetPosition(Length());
    }

    @Override
    public UITextInputDelegate getInputDelegate() {
        return inputDelegate;
    }

    @Override
    public void setInputDelegate(UITextInputDelegate delegate) {
        inputDelegate = delegate;
    }

    @Override
    public UITextInputTokenizer getTokenizer() {
        if (tokenizer == null) {
            tokenizer = new TextBoxTokenizer(GetTextBox());
        }
        return tokenizer;
    }

    // The view the elements are in, which shows the text.
    @Override
    public UIView getTextInputView() {
        Object container = getAccessibilityContainer();
        return container instanceof UIView ? (UIView) container : null;
    }

    @Override
    @NotImplemented("selectionAffinity")
    public UITextStorageDirection getSelectionAffinity() {
        return UITextStorageDirection.Forward;
    }

    @Override
    @NotImplemented("setSelectionAffinity:")
    public void setSelectionAffinity(UITextStorageDirection direction) {
    }

    @Override
    @NotImplemented("insertDictationResultPlaceholder")
    public NSObject getInsertDictationResultPlaceholder() {
        return null;
    }

    @Override
    @NotImplemented("supportsAdaptiveImageGlyph")
    public boolean supportsAdaptiveImageGlyph() {
        return false;
    }

    @Override
    @NotImplemented("setSupportsAdaptiveImageGlyph:")
    public void setSupportsAdaptiveImageGlyph(boolean value) {
    }

    @Override
    @NotImplemented("isEditable")
    public boolean isEditable() {
        return true;
    }

    @Override
    public String getText(UITextRange range) {
        String text = GetText();
        if (text == null || range == null) {
            return "";
        }
        int start = Clamp(TextOffsetRange.StartOf(range));
        int end = Clamp(TextOffsetRange.EndOf(range));
        return text.substring(start, end);
    }

    @Override
    public void replaceText(UITextRange range, String text) {
        if (range == null) {
            return;
        }
        int start = Clamp(TextOffsetRange.StartOf(range));
        int end = Clamp(TextOffsetRange.EndOf(range));
        TextBox_ box = GetTextBox();
        if (end > start) {
            box.Delete(start, end);
        }
        if (text != null && !text.isEmpty()) {
            box.Insert(start, text);
        }
    }

    @Override
    public void setMarkedText(String markedText, @ByVal NSRange selectedRange) {
    }

    @Override
    public void unmarkText() {
    }

    @Override
    public UITextRange getTextRange(UITextPosition from, UITextPosition to) {
        if (from == null || to == null) {
            return null;
        }
        return new TextOffsetRange(Clamp(TextOffsetPosition.OffsetOf(from)), Clamp(TextOffsetPosition.OffsetOf(to)));
    }

    @Override
    public UITextPosition getPosition(UITextPosition position, @MachineSizedSInt long offset) {
        if (position == null) {
            return null;
        }
        long index = TextOffsetPosition.OffsetOf(position) + offset;
        if (index < 0 || index > Length()) {
            return null;
        }
        return new TextOffsetPosition((int) index);
    }

    /*
        Left and right move by characters; up and down by lines, keeping the
        place in the line where the next line is long enough.
     */
    @Override
    public UITextPosition getPosition(UITextPosition position, UITextLayoutDirection direction, @MachineSizedSInt long offset) {
        if (position == null) {
            return null;
        }
        int index = Clamp(TextOffsetPosition.OffsetOf(position));
        if (direction == UITextLayoutDirection.Right) {
            return getPosition(position, offset);
        } else if (direction == UITextLayoutDirection.Left) {
            return getPosition(position, -offset);
        }
        TextBox_ box = GetTextBox();
        int line = box.GetLineIndexOfCharacter(index);
        int column = index - box.GetIndexOfLine(line);
        long target = direction == UITextLayoutDirection.Up ? line - offset : line + offset;
        if (target < 0) {
            return new TextOffsetPosition(0);
        }
        if (target >= box.GetLineCount()) {
            return new TextOffsetPosition(Length());
        }
        int start = box.GetIndexOfLine((int) target);
        int end = box.GetLineEndIndex((int) target);
        return new TextOffsetPosition(Clamp(Math.min(start + column, end)));
    }

    @Override
    public NSComparisonResult comparePositions(UITextPosition position, UITextPosition other) {
        int first = TextOffsetPosition.OffsetOf(position);
        int second = TextOffsetPosition.OffsetOf(other);
        if (first < second) {
            return NSComparisonResult.Ascending;
        } else if (first > second) {
            return NSComparisonResult.Descending;
        }
        return NSComparisonResult.Same;
    }

    @Override
    public @MachineSizedSInt long getOffset(UITextPosition from, UITextPosition to) {
        return TextOffsetPosition.OffsetOf(to) - TextOffsetPosition.OffsetOf(from);
    }

    @Override
    public UITextPosition getPosition(UITextRange range, UITextLayoutDirection direction) {
        if (range == null) {
            return null;
        }
        boolean toEnd = direction == UITextLayoutDirection.Right || direction == UITextLayoutDirection.Down;
        return toEnd ? range.getEnd() : range.getStart();
    }

    @Override
    public UITextRange getCharacterRange(UITextPosition position, UITextLayoutDirection direction) {
        if (position == null) {
            return null;
        }
        int index = Clamp(TextOffsetPosition.OffsetOf(position));
        boolean toEnd = direction == UITextLayoutDirection.Right || direction == UITextLayoutDirection.Down;
        int other = Clamp(toEnd ? index + 1 : index - 1);
        return new TextOffsetRange(index, other);
    }

    // Quorum's text boxes are left to right.
    @Override
    public NSWritingDirection getBaseWritingDirection(UITextPosition position, UITextStorageDirection direction) {
        return NSWritingDirection.LeftToRight;
    }

    @Override
    public void setBaseWritingDirection(NSWritingDirection writingDirection, UITextRange range) {
    }

    /*
        The box's frame on screen stands for every range and caret place:
        the box doesn't report where each character is drawn yet.
     */
    @Override
    public @ByVal CGRect getFirstRect(UITextRange range) {
        return getAccessibilityFrame();
    }

    @Override
    public @ByVal CGRect getCaretRect(UITextPosition position) {
        CGRect frame = getAccessibilityFrame();
        return new CGRect(frame.getX(), frame.getY(), 1, frame.getHeight());
    }

    @Override
    public NSArray<UITextSelectionRect> getSelectionRects(UITextRange range) {
        return new NSArray<UITextSelectionRect>();
    }

    @Override
    public UITextPosition getClosestPosition(@ByVal CGPoint point) {
        return Selection().getStart();
    }

    @Override
    public UITextPosition getClosestPosition(@ByVal CGPoint point, UITextRange range) {
        return range == null ? Selection().getStart() : range.getStart();
    }

    @Override
    public UITextRange getCharacterRange(@ByVal CGPoint point) {
        return null;
    }

    @Override
    @NotImplemented("shouldChangeTextInRange:replacementText:")
    public boolean shouldChangeText(UITextRange range, String text) {
        return true;
    }

    @Override
    @NotImplemented("textStylingAtPosition:inDirection:")
    public UITextInputTextStyle getTextStyling(UITextPosition position, UITextStorageDirection direction) {
        return null;
    }

    @Override
    @NotImplemented("positionWithinRange:atCharacterOffset:")
    public UITextPosition getPosition(UITextRange range, @MachineSizedSInt long offset) {
        return null;
    }

    @Override
    @NotImplemented("characterOffsetOfPosition:withinRange:")
    public @MachineSizedSInt long getCharacterOffset(UITextPosition position, UITextRange range) {
        return 0;
    }

    @Override
    @NotImplemented("insertDictationResult:")
    public void insertDictationResult(NSArray<UIDictationPhrase> dictationResult) {
    }

    @Override
    @NotImplemented("dictationRecordingDidEnd")
    public void dictationRecordingDidEnd() {
    }

    @Override
    @NotImplemented("dictationRecognitionFailed")
    public void dictationRecognitionFailed() {
    }

    @Override
    @NotImplemented("frameForDictationResultPlaceholder:")
    public @ByVal CGRect getDictationResultPlaceholderFrame(NSObject placeholder) {
        return null;
    }

    @Override
    @NotImplemented("removeDictationResultPlaceholder:willInsertResult:")
    public void removeDictationResultPlaceholder(NSObject placeholder, boolean willInsertResult) {
    }

    @Override
    @NotImplemented("insertText:alternatives:style:")
    public void insertText(String text, NSArray<NSString> alternatives, UITextAlternativeStyle style) {
    }

    @Override
    @NotImplemented("setAttributedMarkedText:selectedRange:")
    public void setAttributedMarkedText(NSAttributedString markedText, @ByVal NSRange selectedRange) {
    }

    @Override
    @NotImplemented("insertTextPlaceholderWithSize:")
    public UITextPlaceholder insertTextPlaceholder(@ByVal CGSize size) {
        return null;
    }

    @Override
    @NotImplemented("removeTextPlaceholder:")
    public void removeTextPlaceholder(UITextPlaceholder textPlaceholder) {
    }

    @Override
    @NotImplemented("beginFloatingCursorAtPoint:")
    public void beginFloatingCursor(@ByVal CGPoint point) {
    }

    @Override
    @NotImplemented("updateFloatingCursorAtPoint:")
    public void updateFloatingCursor(@ByVal CGPoint point) {
    }

    @Override
    @NotImplemented("endFloatingCursor")
    public void endFloatingCursor() {
    }

    @Override
    @NotImplemented("caretTransformForPosition:")
    public @ByVal CGAffineTransform caretTransformForPosition(UITextPosition position) {
        return null;
    }

    @Override
    @NotImplemented("editMenuForTextRange:suggestedActions:")
    public UIMenu getEditMenu(UITextRange textRange, NSArray<UIMenuElement> suggestedActions) {
        return null;
    }

    @Override
    @NotImplemented("willPresentEditMenuWithAnimator:")
    public void willPresentEditMenu(UIEditMenuInteractionAnimating animator) {
    }

    @Override
    @NotImplemented("willDismissEditMenuWithAnimator:")
    public void willDismissEditMenu(UIEditMenuInteractionAnimating animator) {
    }

    @Override
    @NotImplemented("insertAdaptiveImageGlyph:replacementRange:")
    public void insertAdaptiveImageGlyph(NSAdaptiveImageGlyph adaptiveImageGlyph, UITextRange replacementRange) {
    }

    @Override
    @NotImplemented("insertAttributedText:")
    public void insertAttributedText(NSAttributedString string) {
    }

    @Override
    @NotImplemented("attributedTextInRange:")
    public NSAttributedString attributedTextInRange(UITextRange range) {
        return null;
    }

    @Override
    @NotImplemented("replaceRange:withAttributedText:")
    public void replaceRange(UITextRange range, NSAttributedString attributedText) {
    }

    @Override
    @NotImplemented("willPresentWritingTools")
    public void willPresentWritingTools() {
    }

    @Override
    @NotImplemented("didDismissWritingTools")
    public void didDismissWritingTools() {
    }

    @Override
    @NotImplemented("insertInputSuggestion:")
    public void insertInputSuggestion(UIInputSuggestion inputSuggestion) {
    }

    // UITextInputTraits: all optional, none given, so UIKit uses its defaults.
    @Override
    @NotImplemented("autocapitalizationType")
    public UITextAutocapitalizationType getAutocapitalizationType() { return null; }
    @Override
    @NotImplemented("setAutocapitalizationType:")
    public void setAutocapitalizationType(UITextAutocapitalizationType v) {}
    @Override
    @NotImplemented("autocorrectionType")
    public UITextAutocorrectionType getAutocorrectionType() { return null; }
    @Override
    @NotImplemented("setAutocorrectionType:")
    public void setAutocorrectionType(UITextAutocorrectionType v) {}
    @Override
    @NotImplemented("spellCheckingType")
    public UITextSpellCheckingType getSpellCheckingType() { return null; }
    @Override
    @NotImplemented("setSpellCheckingType:")
    public void setSpellCheckingType(UITextSpellCheckingType v) {}
    @Override
    @NotImplemented("smartQuotesType")
    public UITextSmartQuotesType getSmartQuotesType() { return null; }
    @Override
    @NotImplemented("setSmartQuotesType:")
    public void setSmartQuotesType(UITextSmartQuotesType v) {}
    @Override
    @NotImplemented("smartDashesType")
    public UITextSmartDashesType getSmartDashesType() { return null; }
    @Override
    @NotImplemented("setSmartDashesType:")
    public void setSmartDashesType(UITextSmartDashesType v) {}
    @Override
    @NotImplemented("smartInsertDeleteType")
    public UITextSmartInsertDeleteType getSmartInsertDeleteType() { return null; }
    @Override
    @NotImplemented("setSmartInsertDeleteType:")
    public void setSmartInsertDeleteType(UITextSmartInsertDeleteType v) {}
    @Override
    @NotImplemented("inlinePredictionType")
    public UITextInlinePredictionType getInlinePredictionType() { return null; }
    @Override
    @NotImplemented("setInlinePredictionType:")
    public void setInlinePredictionType(UITextInlinePredictionType v) {}
    @Override
    @NotImplemented("mathExpressionCompletionType")
    public UITextMathExpressionCompletionType getMathExpressionCompletionType() { return null; }
    @Override
    @NotImplemented("setMathExpressionCompletionType:")
    public void setMathExpressionCompletionType(UITextMathExpressionCompletionType v) {}
    @Override
    @NotImplemented("keyboardType")
    public UIKeyboardType getKeyboardType() { return null; }
    @Override
    @NotImplemented("setKeyboardType:")
    public void setKeyboardType(UIKeyboardType v) {}
    @Override
    @NotImplemented("keyboardAppearance")
    public UIKeyboardAppearance getKeyboardAppearance() { return null; }
    @Override
    @NotImplemented("setKeyboardAppearance:")
    public void setKeyboardAppearance(UIKeyboardAppearance v) {}
    @Override
    @NotImplemented("returnKeyType")
    public UIReturnKeyType getReturnKeyType() { return null; }
    @Override
    @NotImplemented("setReturnKeyType:")
    public void setReturnKeyType(UIReturnKeyType v) {}
    @Override
    @NotImplemented("enablesReturnKeyAutomatically")
    public boolean enablesReturnKeyAutomatically() { return false; }
    @Override
    @NotImplemented("setEnablesReturnKeyAutomatically:")
    public void setEnablesReturnKeyAutomatically(boolean v) {}
    @Override
    @NotImplemented("isSecureTextEntry")
    public boolean isSecureTextEntry() { return false; }
    @Override
    @NotImplemented("setSecureTextEntry:")
    public void setSecureTextEntry(boolean v) {}
    @Override
    @NotImplemented("textContentType")
    public UITextContentType getTextContentType() { return null; }
    @Override
    @NotImplemented("setTextContentType:")
    public void setTextContentType(UITextContentType v) {}
    @Override
    @NotImplemented("passwordRules")
    public UITextInputPasswordRules getPasswordRules() { return null; }
    @Override
    @NotImplemented("setPasswordRules:")
    public void setPasswordRules(UITextInputPasswordRules v) {}
    @Override
    @NotImplemented("writingToolsBehavior")
    public UIWritingToolsBehavior getWritingToolsBehavior() { return null; }
    @Override
    @NotImplemented("setWritingToolsBehavior:")
    public void setWritingToolsBehavior(UIWritingToolsBehavior v) {}
    @Override
    @NotImplemented("allowedWritingToolsResultOptions")
    public UIWritingToolsResultOptions getAllowedWritingToolsResultOptions() { return null; }
    @Override
    @NotImplemented("setAllowedWritingToolsResultOptions:")
    public void setAllowedWritingToolsResultOptions(UIWritingToolsResultOptions v) {}
    @Override
    @NotImplemented("conversationContext")
    public UIConversationContext getConversationContext() { return null; }
    @Override
    @NotImplemented("setConversationContext:")
    public void setConversationContext(UIConversationContext v) {}
    @Override
    @NotImplemented("allowsNumberPadPopover")
    public boolean allowsNumberPadPopover() { return false; }
    @Override
    @NotImplemented("setAllowsNumberPadPopover:")
    public void setAllowsNumberPadPopover(boolean v) {}
}
