package plugins.quorum.Libraries.System;

import java.io.BufferedOutputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.OutputStream;
import quorum.Libraries.Containers.ByteArray_;
import quorum.Libraries.Language.Errors.InputOutputError;

/*
    The Java side of BinaryFileWriter, for desktop computers, iOS and
    Android. It uses only java.io, which MobiVM (iOS) and Android both
    provide; java.nio.file is avoided because older Android versions and
    MobiVM's class library don't have it, as BinaryFileReader found.
*/
public class BinaryFileWriter {
    public java.lang.Object me_ = null;
    private OutputStream stream = null;
    private String openPath = null;

    public void OpenForWriteNative(String path) throws InputOutputError {
        Open(path, false);
    }

    public void OpenForWriteAppendNative(String path) throws InputOutputError {
        Open(path, true);
    }

    private void Open(String path, boolean append) throws InputOutputError {
        Close();
        try {
            stream = new BufferedOutputStream(new FileOutputStream(path, append));
            openPath = path;
        } catch (IOException exception) {
            throw MakeError("I could not open " + path + " for writing", exception);
        }
    }

    public void WriteBytes(ByteArray_ bytes) throws InputOutputError {
        if (stream == null) {
            throw MakeError("Open a file with OpenForWrite before writing bytes to it", null);
        }
        if (bytes == null) {
            throw MakeError("The ByteArray to write is undefined", null);
        }
        try {
            if (bytes instanceof quorum.Libraries.Containers.ByteArray) {
                // The usual case: write the plugin's array directly. A new
                // ByteArray that was never given a size has no array yet.
                byte[] raw = ((quorum.Libraries.Containers.ByteArray) bytes).plugin_.getBytes();
                if (raw != null) {
                    stream.write(raw, 0, raw.length);
                }
            } else {
                // A class that inherits from ByteArray: go through its actions.
                int size = bytes.GetSize();
                for (int i = 0; i < size; i++) {
                    stream.write(bytes.Get(i));
                }
            }
        } catch (IOException exception) {
            throw MakeError("I could not write to " + openPath, exception);
        }
    }

    public void Close() throws InputOutputError {
        if (stream == null) {
            return;
        }
        OutputStream closing = stream;
        String path = openPath;
        stream = null;
        openPath = null;
        try {
            closing.close();
        } catch (IOException exception) {
            throw MakeError("I could not finish writing " + path, exception);
        }
    }

    private InputOutputError MakeError(String message, IOException cause) {
        InputOutputError error = new InputOutputError();
        if (cause != null && cause.getMessage() != null) {
            error.SetErrorMessage(message + ": " + cause.getMessage());
        } else {
            error.SetErrorMessage(message + ".");
        }
        return error;
    }
}
