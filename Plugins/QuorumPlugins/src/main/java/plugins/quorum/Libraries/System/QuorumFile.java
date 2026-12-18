/*
 * To change this template, choose Tools | Templates
 * and open the template in the editor.
 */
package plugins.quorum.Libraries.System;

import java.io.File;

/**
 * A plugin for the "File" class in Quorum, located under Libraries.System.File.
 * 
 * Many methods here are undocumented -- please see the File.quorum class for
 * specifics on each method.
 * 
 * @author Jeff Wilson
 */
public class QuorumFile {
    /*
     * The file (or directory) path this object represents. By default, this is
     * the application's working directory.
     */
    protected String path = "";
    
    /**
     * The working directory this instance of File is using to resolve relative
     * paths. This path always represents an existing directory.
     */
    protected String workingDirectory = defaultWorkingDirectory;

    /*
     * The path and working directory as the program gave them, before any
     * \ is read as / (see Resolve).
     */
    private String givenPath = "";
    private String givenWorkingDirectory = defaultWorkingDirectory;

    /*
     * The "File" object we are representing here on the Java side.
     */
    protected File file = null;
    
    /*
     * The default working directory, stored statically for reuse.
     */
    public static String defaultWorkingDirectory = System.getProperty("user.dir");
    
    /**
     * Set our file to the current directory.
     */
    public QuorumFile() {
        file = new File(defaultWorkingDirectory);
        path = "";
    }
    
    /*
     * This action gets the "last modified" date/time from the system in UNIX
     * timestamp format.
     */
    public long GetLastModifiedNative() {        
        return file.lastModified();
    }

    /*
     * This action gets the directory listing from the system delimited by
     * a newline.
     */
    public String GetDirectoryListingNative() {
        String newline = System.getProperty("line.separator");
        String[] list = file.list();
        // The folder was deleted (or can't be read) after the caller checked
        // it was one, such as while a build or git changes files: an empty
        // listing. File.list returns null then.
        if (list == null) {
            return "";
        }

        // Add our current path onto the end of each file name.
        String prefix = file.getAbsolutePath();
        if (!path.endsWith(File.separator))
            prefix = prefix + File.separator;

        StringBuilder listing = new StringBuilder();
        for (int x = 0; x < list.length; x++) {
            listing.append(prefix).append(list[x]).append(newline);
        }

        return listing.toString();
    }


    /*
     * Get the full-path name of the parent directory as a string.
     */
    public String GetParentDirectoryNative() {
        String parentPath = file.getParent();
        
        if (parentPath == null) {
            return "";
        }
        
        return parentPath;
    }
    

    /*
     * Get the path.
     */
    public String GetPathNative() {
        return this.path;
    }
    
    /*
     * Set the path on the native side.
     */
    public void SetPathNative(String path) {
        givenPath = path;
        Resolve();
    }
    
    /**
     * Get the absolute path of this File object.
     * @return 
     */
    public String getAbsolutePathNative() {
        return this.file.getAbsolutePath();
    }
    
    /*
     * Get the user's current working directory.
     */
    public String GetWorkingDirectoryNative() {
        return workingDirectory;
    }

    /*
        Where the program saves its own data. On desktop computers, the
        program's usual working directory. Phones override it.
     */
    public String GetStorageDirectoryNative() {
        return defaultWorkingDirectory;
    }
    
    /**
     * Set the user's current working directory.
     * @param path
     * @return false if the path does not exist or does not refer to a directory.
     */
    public boolean SetWorkingDirectoryNative(String path) {
        givenWorkingDirectory = path;
        Resolve();
        return true;
    }

    /*
        Works out which file the path names. A path saved on Windows may use
        \ between folders, which Mac, Linux, Android and iOS read as part of
        a file name. There, a path with a \ is first tried as written, since
        a file may really have \ in its name; if no such file exists, each \
        is read as /, as Windows would. Windows reads both, so there the path
        is always used as given.
    */
    private void Resolve() {
        workingDirectory = givenWorkingDirectory;
        path = givenPath;
        file = new File(workingDirectory, path);

        if (File.separatorChar == '\\') {
            return;
        }
        boolean folderHasBackslash = workingDirectory != null && workingDirectory.indexOf('\\') >= 0;
        boolean pathHasBackslash = path != null && path.indexOf('\\') >= 0;
        if (!folderHasBackslash && !pathHasBackslash) {
            return;
        }
        // A real file or folder with \ in its name.
        if (file.exists()) {
            return;
        }
        if (folderHasBackslash) {
            workingDirectory = workingDirectory.replace('\\', '/');
        }
        if (pathHasBackslash) {
            path = path.replace('\\', '/');
        }
        file = new File(workingDirectory, path);
    }
   
    /*
     * This action gets the system's newline character. This varies from
     * platform to platform and is difficult to detect manually. On some
     * systems, it may simply be "\n" (UNIX), and on others, it may be
     * "\r\n" (Windows).
     */
    public String GetSystemNewline() {
        return System.getProperty("line.separator");
    }

    public boolean Exists() {
        return file.exists();
    }
    
    public boolean IsFile() {
        return file.isFile();
    }
    
    public boolean IsDirectory() {
        return file.isDirectory();
    }

    public boolean IsHidden() {
        return file.isHidden();
    }

    public String GetFileName() {
        return file.getName();
    }

    public String GetFileExtension() {
        // The path may not contain an extension (or may not be a file)
        String name = file.getName();
        if (!name.contains("."))
            return "";
        
        int pos = name.lastIndexOf('.');
        return name.substring(pos+1);    
    }

    public double GetFreeDiskSpace() {
        return file.getFreeSpace();
    }

    public double GetTotalDiskSpace() {
        return file.getTotalSpace();
    }

    public double GetFileSize() {
        if (file.isFile()) {
            return file.length();
        }
        
        return 0;
    }

    public boolean Delete() {
        return file.delete();
    }

    public boolean CreateDirectory() {
        return file.mkdir();
    }
    
    public boolean CreateDirectories() {
        return file.mkdirs();
    }

    public boolean Move(String newPath) {
        File newFile = new File(newPath);
        
        if (file.renameTo(newFile)) {
            givenPath = newPath;
            this.path = newPath;
            this.file = new File(this.path);

            return true;
        }
        
        return false;
    }

    /*
        Only a root, such as / or C:\, has no parent, so the disk is asked
        whether it is a folder only then. Checking the parent first matters:
        File:GetDirectoryListing calls this and GetPathFromPath for every
        entry, and asking the disk twice per entry took over a second and a
        half of the project tree's walk in a profile.
    */
    public String GetWorkingDirectoryFromPath(String path) {
        File newFile = new File(path);
        File parent = newFile.getParentFile();
        
        if (parent == null && newFile.isDirectory()) {
            return newFile.getAbsolutePath();
        } else {
            return parent.getAbsolutePath();
        }    
    }

    // As GetWorkingDirectoryFromPath: the disk is asked only for a root.
    public String GetPathFromPath(String path) {
        File newFile = new File(path);
        File parent = newFile.getParentFile();
        
        if (parent == null && newFile.isDirectory()) {
            return "";
        } else {
            return newFile.getName();
        }        
    }
    
    public void SetExecutable(boolean exec) {
        file.setExecutable(exec);
    }
}
