/*
 * To change this license header, choose License Headers in Project Properties.
 * To change this template file, choose Tools | Templates
 * and open the template in the editor.
 */
package plugins.quorum.Libraries.Data.Formats;

import quorum.Libraries.System.File_;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileNotFoundException;
import java.io.IOException;
import java.util.Base64;

/**
 *
 * @author alleew
 */
public class DataEncoder
{
    public java.lang.Object me_ = null;

    public String EncodeImageAsDataURI(File_ quorumFile) throws FileNotFoundException, IOException
    {
        File file = new File(quorumFile.GetAbsolutePath());
        String fileExtension = GetFileExtension(file);
        String result = "data:image/" + GetImageSubtype(fileExtension) + ";base64,";

        // Files.readAllBytes reads the whole file and closes it, which Windows needs before the
        // file can be deleted or moved (a FileInputStream left open kept it locked); a missing
        // file still stops with FileNotFoundException, as before
        if (!file.exists())
            throw new FileNotFoundException(file.getPath());
        try
        {
            byte[] bytes = java.nio.file.Files.readAllBytes(file.toPath());
            result = result + Base64.getEncoder().encodeToString(bytes);
        }
        catch (FileNotFoundException error)
        {
            throw error;
        }
        catch (IOException error)
        {
            throw error;
        }

        return result;
    }

    /*
        The media type's subtype for an image extension: the registered names
        for .jpg and .svg (image/jpeg and image/svg+xml); others, such as png
        and gif, are their own names.
    */
    private String GetImageSubtype(String extension) {
        String lower = extension.toLowerCase();
        if (lower.equals("jpg") || lower.equals("jpeg")) {
            return "jpeg";
        } else if (lower.equals("svg")) {
            return "svg+xml";
        }
        return extension;
    }

    private String GetFileExtension(File file)
    {
        String result = "";
        String name = file.getName();
        int index = name.lastIndexOf('.');
        if (index > 0)
            result = name.substring((index + 1));

        return result;
    }

}
