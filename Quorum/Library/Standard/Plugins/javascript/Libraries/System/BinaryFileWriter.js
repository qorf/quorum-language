/*
    The web side of BinaryFileWriter. A web page can't write to the
    visitor's disk, so the writer collects the bytes and, at Close, offers
    them as a download named after the File's name, as FileWriter does for
    text. OpenForWriteAppend works as OpenForWrite: there is no earlier file
    to add to.
*/
function plugins_quorum_Libraries_System_BinaryFileWriter_(quorumWriter) {
    var me_ = quorumWriter;
    var path = null;
    var parts = null;

    function MakeError(message) {
        var error = new quorum_Libraries_Language_Errors_InputOutputError_();
        error.SetErrorMessage$quorum_text(message);
        return error;
    }

    // The last part of the path or address, without any query.
    function FileName(value) {
        var name = String(value).split("?")[0].split("#")[0];
        name = name.substring(name.lastIndexOf("/") + 1);
        try {
            name = decodeURIComponent(name);
        } catch (e) {
            // Keep the name as it is if it isn't valid percent-encoding.
        }
        return name === "" ? "Download.bin" : name;
    }

    function TypeFromName(name) {
        var extension = name.indexOf(".") >= 0 ? name.split(".").pop().toLowerCase() : "";
        var types = {
            "png": "image/png", "jpg": "image/jpeg", "jpeg": "image/jpeg",
            "gif": "image/gif", "pdf": "application/pdf", "zip": "application/zip",
            "docx": "application/vnd.openxmlformats-officedocument.wordprocessingml.document"
        };
        return types[extension] || "application/octet-stream";
    }

    this.OpenForWriteNative$quorum_text = function (value) {
        path = value;
        parts = [];
    };

    this.OpenForWriteAppendNative$quorum_text = function (value) {
        path = value;
        parts = [];
    };

    this.WriteBytes$quorum_Libraries_Containers_ByteArray = function (bytes) {
        if (parts === null) {
            throw MakeError("Open a file with OpenForWrite before writing bytes to it.");
        }
        if (bytes === null || bytes === undefined) {
            throw MakeError("The ByteArray to write is undefined.");
        }
        var plugin = bytes.plugin_;
        if (plugin && plugin.byteArray) {
            // Copy, since the ByteArray may change before Close.
            var source = plugin.byteArray;
            parts.push(new Uint8Array(source.buffer.slice(source.byteOffset, source.byteOffset + source.byteLength)));
        } else {
            // A class that inherits from ByteArray: go through its actions.
            var size = bytes.GetSize();
            var copy = new Uint8Array(size);
            for (var i = 0; i < size; i++) {
                copy[i] = bytes.Get$quorum_integer(i) & 255;
            }
            parts.push(copy);
        }
    };

    this.Close = function () {
        if (parts === null) {
            return;
        }
        var name = FileName(path);
        var blob = new Blob(parts, { type: TypeFromName(name) });
        parts = null;
        path = null;
        if (typeof document === "undefined") {
            throw MakeError("Writing a file on the web downloads it, which needs a web page; there is none here.");
        }
        var url = URL.createObjectURL(blob);
        var link = document.createElement("a");
        link.href = url;
        link.download = name;
        link.style.display = "none";
        document.body.appendChild(link);
        link.click();
        document.body.removeChild(link);
        // Release the bytes later, so the download isn't cut short.
        setTimeout(function () { URL.revokeObjectURL(url); }, 60000);
    };
}
