package plugins.quorum.Libraries.Interface.Accessibility.accesskit;

import plugins.quorum.Libraries.Interface.Accessibility.AccessKitBinding.*;
import java.util.ArrayList;
import java.util.function.IntPredicate;

abstract class TextKitBase extends ItemKit {
    /*
        AccessKit keeps each word start as one unsigned byte (a character
        index), so a text run can only mark words that start in its first
        256 characters. Later words are left out, which keeps the list sorted.
    */
    private static final int MAXIMUM_WORD_START = 255;

    abstract boolean IsBeginningOfToken(int lineIndex, int charIndexInLine);

    final Node BuildLineBase(int lineIndex, String s) {
        // Each line is its own text run, so its first character starts a word.
        return BuildTextRun(s, true, i -> IsBeginningOfToken(lineIndex, i));
    }

    /*
        Builds a text run: its value, the length of each character in UTF-8
        bytes (a CRLF pair is one character) and the characters where words
        start. firstStartsWord says whether the first character starts a
        word; isWordStart says it for the others, given a Java char index in
        s. TextboxKit splits a line into several runs where styles change,
        and only the first run of a line always starts a word.
    */
    final Node BuildTextRun(String s, boolean firstStartsWord, IntPredicate isWordStart) {
        Node builder = new Node(Role.TEXT_RUN);
        builder.setTextDirection(TextDirection.LEFT_TO_RIGHT);
        builder.setValue(s);
        ArrayList<Byte> characterLengths = new ArrayList<Byte>();
        /*
            The index of the character (an entry in characterLengths, not a
            byte or a Java char) where each word starts.
        */
        ArrayList<Byte> wordStarts = new ArrayList<Byte>();
        // FUTURE: handle combining characters
        for (int i = 0; i < s.length(); ) {
            int characterIndex = characterLengths.size();
            if (characterIndex == 0) {
                if (firstStartsWord) {
                    wordStarts.add((byte) 0);
                }
            } else if (characterIndex <= MAXIMUM_WORD_START && isWordStart.test(i)) {
                // Indexes 128 to 255 become negative Java bytes, but the
                // bits are the same, and AccessKit reads them as unsigned.
                wordStarts.add((byte) characterIndex);
            }
            int next = NextCharacter(s, i);
            characterLengths.add(CharacterByteCount(s, i, next));
            i = next;
        }

        byte[] charLen = new byte[characterLengths.size()];
        byte[] starts = new byte[wordStarts.size()];

        for(int i = 0; i < characterLengths.size(); i++) {
            charLen[i] = characterLengths.get(i).byteValue();
        }

        for(int i = 0; i < wordStarts.size(); i++) {
            starts[i] = wordStarts.get(i).byteValue();
        }
        builder.setCharacterLengths(charLen);
        builder.setWordStarts(starts);

        return builder;
    }

    /*
        The Java char index after the character that starts at i, counting
        characters as BuildTextRun does: a CRLF pair or a surrogate pair is
        one character.
    */
    static int NextCharacter(String s, int i) {
        if (s.charAt(i) == '\r' && (i + 1) < s.length() && s.charAt(i + 1) == '\n') {
            return i + 2;
        }
        return i + Character.charCount(s.codePointAt(i));
    }

    private static byte CharacterByteCount(String s, int start, int next) {
        if (next - start == 2 && s.charAt(start) == '\r') {
            return 2;
        }
        return UTF8ByteCount(s.codePointAt(start));
    }

    private static byte UTF8ByteCount(int codePoint) {
        if (codePoint <= 0x7f) {
            return 1;
        }
        if (codePoint <= 0x7ff) {
            return 2;
        }
        if (codePoint <= 0xffff) {
            return 3;
        }
        if (codePoint <= 0x10ffff) {
            return 4;
        }
        throw new IllegalArgumentException("code point out of range");
    }
}
