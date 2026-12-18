package plugins.quorum.Libraries.Interface;

import plugins.quorum.Libraries.Interface.Accessibility.AccessibilityLanguage;
import java.net.URISyntaxException;
import java.util.HashMap;
import java.util.logging.Level;
import java.util.logging.Logger;

import plugins.quorum.Libraries.Game.DesktopDisplay;
import plugins.quorum.Libraries.Game.GameStateManager;
import quorum.Libraries.Containers.Array_;
import quorum.Libraries.Containers.Iterator_;
import quorum.Libraries.Game.DesktopDisplay_;
import quorum.Libraries.Game.Shapes.Rectangle_;
import quorum.Libraries.Interface.Controls.ButtonGroup_;
import quorum.Libraries.Interface.Controls.Button_;
import quorum.Libraries.Interface.Controls.ListItem_;
import quorum.Libraries.Interface.Controls.List_;
import quorum.Libraries.Interface.Item_;
import quorum.Libraries.Language.Types.Text_;
import quorum.Libraries.Interface.Controls.TextBox_;
import quorum.Libraries.Interface.Controls.MenuItem_;
import quorum.Libraries.Interface.Controls.MenuRoot_;
import quorum.Libraries.Interface.Controls.ProgressBar_;
import quorum.Libraries.Interface.Controls.Slider_;
import quorum.Libraries.Interface.Controls.Tooltip_;
import quorum.Libraries.Interface.Controls.ComboBox_;
import quorum.Libraries.Interface.Controls.ColorWell_;
import quorum.Libraries.Interface.Controls.Calendar_;
import quorum.Libraries.System.CalendarDate_;
import quorum.Libraries.Interface.Controls.Control_;
import quorum.Libraries.Interface.Controls.RadioButton_;
import quorum.Libraries.Interface.Controls.Spreadsheet_;
import quorum.Libraries.Interface.Controls.TabPane_;
import quorum.Libraries.Interface.Controls.Tab_;
import quorum.Libraries.Interface.Controls.TextField_;
import quorum.Libraries.Interface.Controls.TextRange_;
import quorum.Libraries.Interface.Controls.TextStructure_;
import quorum.Libraries.Interface.Controls.TextStyles.TextHighlight_;
import quorum.Libraries.Interface.Controls.TextStyles.TextStyle_;
import quorum.Libraries.Interface.Controls.ToggleButton_;
import quorum.Libraries.Interface.Controls.TreeItem_;
import quorum.Libraries.Interface.Controls.TreeTableCell_;
import quorum.Libraries.Interface.Controls.TreeTableColumn_;
import quorum.Libraries.Interface.Controls.TreeTable_;
import quorum.Libraries.Interface.Controls.Tree_;
import quorum.Libraries.Interface.Events.MenuChangeEvent_;
import quorum.Libraries.Interface.Events.TextChangeEvent_;
import quorum.Libraries.Interface.Events.TreeChangeEvent_;
import quorum.Libraries.Interface.Events.TreeTableChangeEvent;
import quorum.Libraries.Interface.Events.TreeTableChangeEvent_;
import quorum.Libraries.Interface.Item2D_;
import quorum.Libraries.Interface.Item3D_;
import quorum.Libraries.Interface.Selections.SpreadsheetSelection_;
import quorum.Libraries.Interface.Selections.TabPaneSelection_;
import quorum.Libraries.Interface.Selections.TextBoxSelection_;
import quorum.Libraries.Interface.Selections.TextFieldSelection_;
import quorum.Libraries.Interface.Selections.TreeSelection_;
import quorum.Libraries.Language.Object_;


/**
 * This is the Java Windows side of the Accessibility. 
 * 
 * @author Matthew Raybuck, William Allee, and Andreas Stefik
 */
public class AccessibilityManager 
{
    enum AccessibilityCodes {
        NOT_ACCESSIBLE,
        ITEM,
        CUSTOM,
        CHECKBOX,
        RADIO_BUTTON,
        BUTTON,
        TOGGLE_BUTTON,
        TEXTBOX,
        MENU_BAR,
        MENU_ITEM,
        PANE,
        TREE,
        TREE_ITEM,
        TOOLBAR,
        TAB,
        TAB_PANE,
        TABLE,
        CELL,
        TREE_TABLE_CELL,
        TEXT_FIELD,
        LIST,
        LIST_ITEM,
        TREE_TABLE,
        DIALOG,
        POPUP_MENU,
        PROGRESS_BAR,
        GROUP,
        CHART,
        CHART_ITEM,
        CHART_SECTION,

        LABEL,
        SLIDER,
        TOOLTIP,
        COMBO_BOX,
        COLOR_WELL,
        CALENDAR
    }
            
    enum MenuChanges {
        EXPANDED,
        COLLAPSED;
    }
    
    enum TreeChanges {
        EXPANDED,
        COLLAPSED;
    }
    
    enum TreeTableChanges {
        EXPANDED,
        COLLAPSED;
    }
    
    private static final HashMap<Integer, AccessibilityCodes> ACCESSIBILITYCODES_MAP = new HashMap<>();
    private static final HashMap<Integer, MenuChanges> MENUCHANGES_MAP = new HashMap<>();
    private static final HashMap<Integer, TreeChanges> TREECHANGES_MAP = new HashMap<>();
    private static final HashMap<Integer, TreeTableChanges> TREE_TABLE_CHANGES_MAP = new HashMap<>();
    private static final quorum.Libraries.Interface.Item ACCESSIBILITYCODES = new quorum.Libraries.Interface.Item();
    private static final quorum.Libraries.Interface.Events.MenuChangeEvent MENUCHANGECODES = new quorum.Libraries.Interface.Events.MenuChangeEvent();
    private static final quorum.Libraries.Interface.Events.TreeChangeEvent TREECHANGECODES = new quorum.Libraries.Interface.Events.TreeChangeEvent();
    private static final TreeTableChangeEvent TREE_TABLE_CHANGE_CODES = new quorum.Libraries.Interface.Events.TreeTableChangeEvent();
    
    static
    {
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__NOT_ACCESSIBLE_(), AccessibilityCodes.NOT_ACCESSIBLE);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__ITEM_(), AccessibilityCodes.ITEM);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__CUSTOM_(), AccessibilityCodes.CUSTOM);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__CHECKBOX_(), AccessibilityCodes.CHECKBOX);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__RADIO_BUTTON_(), AccessibilityCodes.RADIO_BUTTON);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__BUTTON_(), AccessibilityCodes.BUTTON);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__TOGGLE_BUTTON_(), AccessibilityCodes.TOGGLE_BUTTON);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__TEXTBOX_(), AccessibilityCodes.TEXTBOX);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__MENU_BAR_(), AccessibilityCodes.MENU_BAR);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__MENU_ITEM_(), AccessibilityCodes.MENU_ITEM);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__PANE_(), AccessibilityCodes.PANE);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__TREE_(), AccessibilityCodes.TREE);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__TREE_ITEM_(), AccessibilityCodes.TREE_ITEM);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__TOOLBAR_(), AccessibilityCodes.TOOLBAR);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__TAB_(), AccessibilityCodes.TAB);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__TAB_PANE_(), AccessibilityCodes.TAB_PANE);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__TABLE_(), AccessibilityCodes.TABLE);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__CELL_(), AccessibilityCodes.CELL);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__TREE_TABLE_CELL_(), AccessibilityCodes.TREE_TABLE_CELL);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__TEXT_FIELD_(), AccessibilityCodes.TEXT_FIELD);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__LIST_(), AccessibilityCodes.LIST);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__LIST_ITEM_(), AccessibilityCodes.LIST_ITEM);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__TREE_TABLE_(), AccessibilityCodes.TREE_TABLE);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__TEXT_FIELD_(), AccessibilityCodes.TEXT_FIELD);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__DIALOG_(), AccessibilityCodes.DIALOG);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__POPUP_MENU_(), AccessibilityCodes.POPUP_MENU);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__PROGRESS_BAR_(), AccessibilityCodes.PROGRESS_BAR);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__GROUP_(), AccessibilityCodes.GROUP);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__CHART_(), AccessibilityCodes.CHART);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__CHART_ITEM_(), AccessibilityCodes.CHART_ITEM);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__CHART_SECTION_(), AccessibilityCodes.CHART_SECTION);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__LABEL_(), AccessibilityCodes.LABEL);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__SLIDER_(), AccessibilityCodes.SLIDER);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__TOOLTIP_(), AccessibilityCodes.TOOLTIP);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__COMBO_BOX_(), AccessibilityCodes.COMBO_BOX);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__COLOR_WELL_(), AccessibilityCodes.COLOR_WELL);
        ACCESSIBILITYCODES_MAP.put(ACCESSIBILITYCODES.Get_Libraries_Interface_Item__CALENDAR_(), AccessibilityCodes.CALENDAR);

        MENUCHANGES_MAP.put(MENUCHANGECODES.Get_Libraries_Interface_Events_MenuChangeEvent__OPENED_(), MenuChanges.EXPANDED);
        MENUCHANGES_MAP.put(MENUCHANGECODES.Get_Libraries_Interface_Events_MenuChangeEvent__CLOSED_(), MenuChanges.COLLAPSED);
        TREECHANGES_MAP.put(TREECHANGECODES.Get_Libraries_Interface_Events_TreeChangeEvent__OPENED_(), TreeChanges.EXPANDED);
        TREECHANGES_MAP.put(TREECHANGECODES.Get_Libraries_Interface_Events_TreeChangeEvent__CLOSED_(), TreeChanges.COLLAPSED);
        TREE_TABLE_CHANGES_MAP.put(TREE_TABLE_CHANGE_CODES.Get_Libraries_Interface_Events_TreeTableChangeEvent__OPENED_(), TreeTableChanges.EXPANDED);
        TREE_TABLE_CHANGES_MAP.put(TREE_TABLE_CHANGE_CODES.Get_Libraries_Interface_Events_TreeTableChangeEvent__CLOSED_(), TreeTableChanges.COLLAPSED);
        
        try
        {
            java.io.File file = new java.io.File(AccessibilityManager.class.getProtectionDomain().getCodeSource().getLocation().toURI().getPath());
            String runLocation = file.getParentFile().getAbsolutePath();

            //Accessibility is part of Windows.dll, which Game.java has usually
            //loaded already. Loading it again is harmless.
            System.load(runLocation + "\\jni\\Windows.dll");
            String windowTitle = GameStateManager.game.GetDesktopConfiguration().Get_Libraries_Game_DesktopConfiguration__title_();
            InitializeAccessibilityNative(org.lwjgl.glfw.GLFWNativeWin32.glfwGetWin32Window(DesktopDisplay.window), windowTitle);
//            DesktopDisplay.ForceWindowVisible();
        }
        catch (URISyntaxException ex) 
        {
            Logger.getLogger(AccessibilityManager.class.getName()).log(Level.SEVERE, null, ex);
        }
    } 
    
    public AccessibilityManager(){};
    public java.lang.Object me_ = null;
    
    private static volatile long frameCount = 0;
    
    /** Container to associate the Quorum item with its respective native pointer. */
    private static final HashMap<Item_, Long> ITEM_MAP = new HashMap<>();

    /* Native Windows API (Win32) Function Declarations */
    private static native void InitializeAccessibilityNative(long GLFW_WindowHandle, String windowName);
    private native void ShutdownAccessibilityNative();
    
    /**
     Accessible Object Creation Functions
    */
    private native long CreateItemNative(long parent, String name, String description, Item_ item);
    private native long CreateButtonNative(long parent, String name, String description, Item_ item);
    private native long CreateCheckBoxNative(long parent, String name, String description, Item_ item);
    private native long CreateRadioButtonNative(long parent, String name, String description, long group, Item_ item);
    private native long CreateTextBoxNative(long parent, String name, String description, TextBox_ quorumSelf);
    private native long CreateTextFieldNative(long parent, String name, String description, TextField_ quorumField);
    private native long CreateMenuBarNative(long parent, String name, Item_ item);
    private native long CreateMenuNative(long parent, String name, Item_ item); //popup menus are called Menus in UIA
    private native long CreateProgressBarNative(long parent, String name, String description, Item_ item);
    private native long CreateSliderNative(long parent, String name, String description, Item_ item);
    private native long CreateTooltipNative(long parent, String name, String description, boolean hasContent, Item_ item);
    private native long CreateComboBoxNative(long parent, String name, String description, Item_ item);
    private native long CreateColorWellNative(long parent, String name, String description, Item_ item);
    private native long CreateCalendarNative(long parent, String name, String description, Item_ item);
    private native long CreateTreeNative(long parent, String name, Item_ item);
    private native long CreateTabPaneNative(long parent, String name, Item_ item);
    private native long CreateTabNative(long parent, String name, Item_ item);
    private native long CreateToolBarNative(long parent, String name, Item_ item);
    private native long CreateDialogNative(long parent, String name, Item_ item);
    private native long CreateListNative(long parent, String name, Item_ item);
    private native long CreateListItemNative(long parent, String name, Item_ item);
    private native long CreateSpreadsheetNative(long parent, String name, Item_ item);
    private native long CreateCellNative(long parent, String name, Item_ item, boolean isTreeCell);
    private native long CreateTreeTableNative(long parent, String name, Item_ item);
    private native long CreateMenuItemNative(long parent, String name, String shortcut, boolean isMenu, long parentMenu, long parentMenuBar, Item_ item, boolean isPopupMenu);
    private native long CreateTreeItemNative(long parent, String name, String description, boolean isMenu, boolean isExpanded, long parentMenu, long parentMenuBar, Item_ item);
    private native long CreateGroupNative(long parent, String name, String description, Item_ item);
    private native boolean RemoveNative(long itemToRemove);
    private native boolean RemovePopupMenuItemNative(long itemToRemove);
    private native boolean RemoveMenuItemNative(long itemToRemove);
    private native boolean RemoveTreeItemNative(long itemToRemove);

    
    /**
    Accessible Object Event Response Functions
    */
    private native boolean ButtonInvoked(long nativePointer);
    private native boolean ProgressBarValueChanged(long nativePointer, double value);
    private native boolean SliderValueChangedNative(long nativePointer, double value);
    private native boolean TooltipOpenedNative(long nativePointer);
    private native boolean TooltipClosedNative(long nativePointer);
    private native boolean ComboBoxExpandCollapseNative(long nativePointer, boolean open);
    private native boolean ColorWellChangedNative(long nativePointer);
    private native boolean CalendarChangedNative(long nativePointer);
    private native boolean SpreadsheetChangedNative(long nativePointer);
    private native boolean ToggleButtonToggled(long nativePointer, boolean selected);
    private native boolean NameChangedNative(long nativePointer, String name);
    private native boolean DescriptionChangedNative(long nativePointer, String description);
    private native boolean LanguageChangedNative(long nativePointer, String language);
    private native boolean TextBoxTextSelectionChangedNative(long nativePointer);
    private native boolean TextFieldTextSelectionChangedNative(long nativePointer);
    private native boolean TextBoxTextChangedNative(long nativePointer);
    private native boolean TextFieldTextChangedNative(long nativePointer);
    private native boolean TextFieldPasswordPropertyChangedNative(long nativePointer, boolean isPassword);
    private native long SetFocusNative(long nativePointer);
    private native boolean SetActivePartNative(long focusPointer, long partPointer);
    private native boolean SelectMenuItemNative(long selectedMenuItem);
    private native boolean SelectListItemNative(long selectedListItem);
    private native boolean DeselectMenuItemNative(long menubar);
    private native boolean SelectCellNative(long cellPointer);
    private native boolean SelectRadioButtonNative(long buttonPointer);
    private native boolean MenuExpandedNative(long nativePointer);
    private native boolean MenuCollapsedNative(long nativePointer);
    private native boolean SelectTreeItemNative(long selectedMenuItem);
    private native boolean SubtreeExpandedNative(long nativePointer);
    private native boolean SubtreeCollapsedNative(long nativePointer);
    private native boolean TreeTableRowExpandedNative(long nativePointer);
    private native boolean TreeTableRowCollapsedNative(long nativePointer);
    private native void NotifyTextBoxNative(long nativePointer, String say);
    private native void NotifyClients(long nativePointer, String say, int type);
    private native void ReselectTreeItemNative(long nativePointer);
    
    private native boolean IsScreenReaderListeningNative();
    
    // Shutdown: Closes the COM library on the native level.
    public void Shutdown()
    {
        ShutdownAccessibilityNative();
    }
    
    public boolean IsScreenReaderListening() {
        return IsScreenReaderListeningNative();
    }
    
    public boolean NativeAdd(Item_ item)
    {
        long nativePointer;
        AccessibilityCodes code = ACCESSIBILITYCODES_MAP.get(item.GetAccessibilityCode());
        if (ITEM_MAP.get(item) != null)
            return true;

        if (code == AccessibilityCodes.NOT_ACCESSIBLE)
            return false;

        long parentLong = GetAccessibleParentHelper(item);
        switch(code)
        {
            case ITEM:
                nativePointer = CreateItemNative(parentLong, item.GetName(), GetHelpText(item), item);
                break;
            case CUSTOM:
                // Not implemented yet. Create as Item for now.
                nativePointer = CreateItemNative(parentLong, item.GetName(), GetHelpText(item), item);
                break;
            case CHART:
                // Not implemented yet. Create as Item for now.
                nativePointer = CreateItemNative(parentLong, item.GetName(), GetHelpText(item), item);
                break;
            case CHART_ITEM:
                // Not implemented yet. Create as Item for now.
                nativePointer = CreateItemNative(parentLong, item.GetName(), GetHelpText(item), item);
                break;
            case CHART_SECTION:
                // Not implemented yet. Create as Item for now.
                nativePointer = CreateItemNative(parentLong, item.GetName(), GetHelpText(item), item);
                break;
            case LABEL:
                // Not implemented yet. Create as Item for now.
                nativePointer = CreateItemNative(parentLong, item.GetName(), GetHelpText(item), item);
                break;
            // For now, consider TOGGLE_BUTTON and CHECKBOX to be identical cases.
            case TOGGLE_BUTTON:
            case CHECKBOX:
                nativePointer = CreateCheckBoxNative(parentLong, item.GetName(), GetHelpText(item), item);
                break;
            case RADIO_BUTTON:
                RadioButton_ button = (RadioButton_)item;
                ButtonGroup_ group = button.GetButtonGroup();
                long groupPointer = GetItemPointer(group);
                if (groupPointer < 0)
                    groupPointer = 0;
                nativePointer = CreateRadioButtonNative(parentLong, item.GetName(), GetHelpText(item), groupPointer, item);
                break;
            case TABLE:
                nativePointer = CreateSpreadsheetNative(parentLong, item.GetName(), item);
                break;
            case TREE_TABLE:
                nativePointer = CreateTreeTableNative(parentLong, item.GetName(), item);
                break;
            case CELL:
                nativePointer = CreateCellNative(parentLong, item.GetName(), item, false);
                break;
            case TREE_TABLE_CELL:
                nativePointer = CreateCellNative(parentLong, item.GetName(), item, true);
                break;
            case LIST:
                nativePointer = CreateListNative(parentLong, item.GetName(), item);
                break;
            case LIST_ITEM:
                ListItem_ listItem = (ListItem_)item;
                List_ list = listItem.GetList();
                long listItemLong = GetItemPointer(list);
                nativePointer = CreateListItemNative(listItemLong, item.GetName(), item);
                break;
            case BUTTON:
                nativePointer = CreateButtonNative(parentLong, item.GetName(), GetHelpText(item), item);
                break;
            case GROUP:
                nativePointer = CreateGroupNative(parentLong, item.GetName(), GetHelpText(item), item);
                break;
            case TEXTBOX:
                TextBox_ textbox = (TextBox_)item;
                nativePointer = CreateTextBoxNative(parentLong, textbox.GetName(), GetHelpText(textbox), textbox);
                if (nativePointer != 0 && textbox.IsEmpty() == false)
                {
                    // Push down the textbox's starting text.
                    TextBoxTextChangedNative(nativePointer);
                }
                
                break;
            case TEXT_FIELD:
                TextField_ textField = (TextField_)item;
                nativePointer = CreateTextFieldNative(parentLong, textField.GetName(), GetHelpText(textField), textField);
                if (nativePointer != 0 && textField.IsEmpty() == false)
                {
                    // Push down the textbox's starting text.
                    TextFieldTextChangedNative(nativePointer);
                }
                break;
            case MENU_BAR:
                nativePointer = CreateMenuBarNative(parentLong, item.GetName(), item);
                break;
            case POPUP_MENU:
                nativePointer = CreateMenuNative(parentLong, item.GetName(), item);
                break;
            case PROGRESS_BAR:
                nativePointer = CreateProgressBarNative(parentLong, item.GetName(), GetHelpText(item), item);
                break;
            case SLIDER:
                nativePointer = CreateSliderNative(parentLong, item.GetName(), GetHelpText(item), item);
                break;
            case TOOLTIP:
            {
                // A tooltip of plain text is one element named with its words;
                // one with content, such as buttons, is a pane holding them.
                boolean hasContent = false;
                if (item instanceof Tooltip_ && ((Tooltip_) item).GetContent() != null)
                    hasContent = true;
                nativePointer = CreateTooltipNative(parentLong, item.GetName(), item.GetDescription(), hasContent, item);
            }
                break;
            case COMBO_BOX:
            {
                // A combo box is a text field whose list opens below it.
                TextField_ comboField = (TextField_)item;
                nativePointer = CreateComboBoxNative(parentLong, item.GetName(), GetHelpText(item), item);
                if (nativePointer != 0 && comboField.IsEmpty() == false)
                {
                    // Push down the combo box's starting text.
                    TextFieldTextChangedNative(nativePointer);
                }
                if (nativePointer != 0 && item instanceof ComboBox_ && ((ComboBox_) item).IsOpen())
                    ComboBoxExpandCollapseNative(nativePointer, true);
            }
                break;
            case COLOR_WELL:
                nativePointer = CreateColorWellNative(parentLong, item.GetName(), GetHelpText(item), item);
                break;
            case CALENDAR:
                nativePointer = CreateCalendarNative(parentLong, item.GetName(), GetHelpText(item), item);
                break;
            case MENU_ITEM:
                MenuItem_ menuItem = (MenuItem_)item;
                
                // Get parent MenuItem pointer if it exists.
                Long parentMenuItem = ITEM_MAP.get((Item_)menuItem.GetParentMenu());
                long parentMenu = 0;
                
                // If the parent menu exists then pass that down.
                // Otherwise, native code will take care of the rest.
                if (parentMenuItem != null)
                    parentMenu = parentMenuItem;
                
                // Get parent MenuBar
                Long menuBar = ITEM_MAP.get((Item_)menuItem.GetMenuRoot());
                
                if (menuBar == null)
                    return false;
                
                if(menuItem.GetAccessibilityCode() == menuItem.Get_Libraries_Interface_Item__POPUP_MENU_()) {
                    nativePointer = CreateMenuItemNative(parentLong, menuItem.GetName(), menuItem.GetShortcut(), menuItem.IsMenu(), parentMenu, menuBar, item, true);
                } else {
                    nativePointer = CreateMenuItemNative(parentLong, menuItem.GetName(), menuItem.GetShortcut(), menuItem.IsMenu(), parentMenu, menuBar, item, false);
                }
                break;
            case TREE:
                nativePointer = CreateTreeNative(parentLong, item.GetName(), item);
                break;
            case TREE_ITEM:
            {
                TreeItem_ treeItem = (TreeItem_)item;
                // Get parent MenuItem pointer if it exists.
                Long parentTreeItem = ITEM_MAP.get((Item_)treeItem.GetParentTreeItem());
                long parentSubtree = 0;
                
                // If the parent subtree exists then pass that down.
                // Otherwise, native code will take care of the rest.
                if (parentTreeItem != null)
                    parentSubtree = parentTreeItem;
                
                // Get parent Tree
                Long parentTree = ITEM_MAP.get((Item_)treeItem.GetTree());
                
                if (parentTree == null)
                    return false;
                    
                nativePointer = CreateTreeItemNative(parentLong, treeItem.GetName(), 
                        GetHelpText(treeItem), treeItem.IsSubtree(), 
                        treeItem.IsOpen(), parentSubtree, parentTree, treeItem);
            }
                break;
            case TOOLBAR:
                nativePointer = CreateToolBarNative(parentLong, item.GetName(), item);
                break;
            case TAB_PANE:
                nativePointer = CreateTabPaneNative(parentLong, item.GetName(), item);
                break;
            case TAB:
                Tab_ tab = (Tab_)item;
                TabPane_ pane = tab.GetTabPane();
                long paneLong = GetItemPointer(pane);
                nativePointer = CreateTabNative(paneLong, item.GetName(), item);
                break;
            case DIALOG:
                nativePointer = CreateDialogNative(parentLong, item.GetName(), item);
                break;
            default: //if the code doesn't match one of these, don't add it, including the NOT_ACCESSIBLE 
                nativePointer = 0;
                break;
        }
        
        if (nativePointer == 0) {
            return false;
        }

        // Add item and respective pointer to collection.
        ITEM_MAP.put(item, nativePointer);

        // The language its text is in, when something says (UIA's culture).
        String language = AccessibilityLanguage.Get(item);
        if (!language.isEmpty()) {
            SendLanguage(nativePointer, language);
        }

        // If the Item was a ToggleButton (or Checkbox), and it was already toggled, trigger an update so the UIA info is up to date.
        if (item instanceof ToggleButton_)
        {
            ToggleButton_ toggle = (ToggleButton_)item;
            if (((ToggleButton_) item).GetToggleState())
            {
                OnToggleButtonToggle(toggle);
            }
        }

        return true;
    }
    
    private long GetItemPointer(Item_ item) {
        long parentLong = -1;
        if(item != null) {
            Long l = ITEM_MAP.get(item);
            if(l != null) {
                parentLong = l;
            }
        }
        return parentLong;
    }
    
    private long GetAccessibleParentHelper(Item_ item) {
        Item_ parent = item.GetAccessibleParent();
        long parentLong = -1;
        if(parent != null) {
            Long l = ITEM_MAP.get( parent);
            if(l != null) {
                parentLong = l;
            }
        }
        return parentLong;
    }
    
    public void Notify(Item_ item, String say, int type) {
        Long itemToNotify = ITEM_MAP.get(item);
        if (itemToNotify == null)
            return;
        
        NotifyClients(itemToNotify, say, type);
    }
    
    public boolean NativeRemove(Item_ item)
    {
        Long itemToRemove = ITEM_MAP.get(item);
        AccessibilityCodes code = ACCESSIBILITYCODES_MAP.get(item.GetAccessibilityCode());
        boolean wasRemoved = false;
        
        // Retreive native pointer for given object
        if (itemToRemove == null)
            return true;

        switch (code)
        {
            case MENU_ITEM:
                MenuItem_ mi = (MenuItem_) item;
                MenuRoot_ root = mi.GetMenuRoot();
                int parentCode = root.GetAccessibilityCode();
                if (parentCode == root.Get_Libraries_Interface_Item__POPUP_MENU_())
                {
                    wasRemoved = RemovePopupMenuItemNative(itemToRemove);
                } else
                {
                    wasRemoved = RemoveMenuItemNative(itemToRemove);
                }
                break;
            case TREE_ITEM:
                wasRemoved = RemoveTreeItemNative(itemToRemove);
                break;
            case TABLE:
                wasRemoved = RemoveNative(itemToRemove);
                break;
            case CELL:
                wasRemoved = RemoveNative(itemToRemove);
                break;
            default:
                wasRemoved = RemoveNative(itemToRemove);
                break;
        }
        
        if (wasRemoved) {
            ITEM_MAP.remove(item);
        }
        return true;
    }
    
    public boolean Select(Item_ item)
    {
        Long selectedItem;
        AccessibilityCodes code = ACCESSIBILITYCODES_MAP.get(item.GetAccessibilityCode());
        boolean selected;
        selectedItem = ITEM_MAP.get(item);

        if (selectedItem == null) {
            return false;
        }
        switch(code)
        {
            case MENU_ITEM:
                selected = SelectMenuItemNative(selectedItem);
                break;
            case TREE_ITEM:
                selected = SelectTreeItemNative(selectedItem);
                break;
            case LIST_ITEM:
                selected = SelectListItemNative(selectedItem);
                break;
            case CELL:
            case TREE_TABLE_CELL:
                selected = SelectCellNative(selectedItem);
                break;
            case RADIO_BUTTON:
                selected = SelectRadioButtonNative(selectedItem);
            default:
                selected = false;
        }
        return selected;
    }
    
    public void NativeReselect(TreeItem_ item)
    {
        Long selectingItem = ITEM_MAP.get(item);
        if (selectingItem == null)
            return;
        
        ReselectTreeItemNative(selectingItem);
    }
    
    public boolean Deselect(Item_ item)
    {
        Long deselectedItem;
        AccessibilityCodes code = ACCESSIBILITYCODES_MAP.get(item.GetAccessibilityCode());
        boolean Deselected;
        switch(code)
        {
            case MENU_ITEM:
                // Retreive native pointer for given object
                deselectedItem = ITEM_MAP.get(item);
                                
                if (deselectedItem != null)
                    Deselected = DeselectMenuItemNative(deselectedItem);
                else
                    Deselected = false;
                
                break;
            default:
                Deselected = false;
        }
        return Deselected;
    }
    
    /** SetFocus: Sets the focus to the specified item in UI Automation. This will also update what item has focus within the
               Accessibility Manager.
          Returns: boolean of success or failure.
    * */
    public boolean SetFocus(Item_ item)
    {
        Long nativePointer = ITEM_MAP.get(item);
        if (nativePointer != null)
        {
            boolean result = SetFocusNative(nativePointer) != 0;
            return result;
        }
        else
        {
            return false;
        }
    }
    
    /*
        The focused item's active part changed, such as a combo box's
        highlighted row: UI Automation's focus moves to the part, while the
        Quorum focus stays on the item. A part with no native item yet is
        added first. With no part, the focus goes back to the item.
    */
    public void SetActivePart(Item_ focus, Item_ active)
    {
        Long focusPointer = ITEM_MAP.get(focus);
        if (focusPointer == null)
            return;

        long partPointer = 0;
        if (active != null && active != focus)
        {
            Long pointer = ITEM_MAP.get(active);
            if (pointer == null && NativeAdd(active))
                pointer = ITEM_MAP.get(active);
            if (pointer != null)
                partPointer = pointer;
        }
        SetActivePartNative(focusPointer, partPointer);
    }
    
    public boolean NativeMenuChanged(MenuChangeEvent_ event)
    {
        Item_ item = event.GetMenuItem();
        Long itemToChange = ITEM_MAP.get(item);
        MenuChanges code = MENUCHANGES_MAP.get(event.GetEventType());
        boolean wasChanged = false;
        
        // Retreive native pointer for given object
        if (itemToChange == null) {
            return true;
        }
        
        switch(code)
        {
            case EXPANDED:
            {
                wasChanged = MenuExpandedNative(itemToChange);
                break;
            }
            case COLLAPSED:
            {
                wasChanged = MenuCollapsedNative(itemToChange);
                break;
            }
            default:
        }
        return wasChanged;
    }
    
    public boolean NativeTreeChanged(TreeChangeEvent_ event)
    {
        Item_ item = event.GetTreeItem();
        Long itemToChange = ITEM_MAP.get(item);
        TreeChanges code = TREECHANGES_MAP.get(event.GetEventType());
        boolean wasChanged = false;
        
        // Retreive native pointer for given object
        if (itemToChange == null) {
            return true;
        }
        switch(code)
        {
            case EXPANDED:
            {
                wasChanged = SubtreeExpandedNative(itemToChange);
                break;
            }
            case COLLAPSED:
            {
                wasChanged = SubtreeCollapsedNative(itemToChange);
                break;
            }
            default:
        }
        return wasChanged;
    }
    
    public boolean NativeTreeTableChanged(TreeTableChangeEvent_ event)
    {
        Array_ cells = event.GetTreeTableCells();
        if (cells.IsEmpty())
            return false;
        
        Item_ item = (Item_)cells.Get(0);
        Long itemToChange = ITEM_MAP.get(item);
        TreeTableChanges code = TREE_TABLE_CHANGES_MAP.get(event.GetEventType());
        boolean wasChanged = false;
        
        // Retreive native pointer for given object
        if (itemToChange == null) {
            return true;
        }
        switch(code)
        {
            case EXPANDED:
            {
                wasChanged = TreeTableRowExpandedNative(itemToChange);
                break;
            }
            case COLLAPSED:
            {
                wasChanged = TreeTableRowCollapsedNative(itemToChange);
                break;
            }
            default:
        }
        return wasChanged;
    }
    
    public void TextSelectionChanged(TextBoxSelection_ selection)
    {
        TextBox_ textbox = selection.GetTextBox();
        if (textbox == null) {
            return;
        }
        Long nativePointer = ITEM_MAP.get((Item_)textbox);
        
        if (nativePointer == null) {
            return;
        }
        TextBoxTextSelectionChangedNative(nativePointer);
    }
    
    public void TextSelectionChanged(TextFieldSelection_ selection)
    {
        TextField_ textField = selection.GetTextField();
        if (textField == null) {
            return;
        }
        Long nativePointer = ITEM_MAP.get((Item_)textField);
        
        if (nativePointer == null) {
            return;
        }
        TextFieldTextSelectionChangedNative(nativePointer);
    }
    
    public void NativeTextChanged(TextBox_ textBox, TextChangeEvent_ event)
    {
        if (ITEM_MAP.containsKey(textBox) == false)
            return;
        
        long nativePointer = ITEM_MAP.get((Item_)textBox);
        
        int length = event.GetDeletedText().length();
        
        TextBoxTextChangedNative(nativePointer);
    }
    
    /*
        A rich text box rebuilt its structure (headings, links, styles) for
        part of its text. The Windows text providers read the structure from
        Java each time a screen reader asks, with nothing kept, so all this
        has to do is tell UI Automation the text changed so screen readers
        ask again. The range is not needed for that.
    */
    public void NativeStructureChanged(TextBox_ box, int startIndex, int endIndex)
    {
        if (ITEM_MAP.containsKey(box) == false)
            return;

        long nativePointer = ITEM_MAP.get((Item_)box);
        TextBoxTextChangedNative(nativePointer);
    }

    public void NativeTextChanged(TextField_ textField, TextChangeEvent_ event)
    {
        if (ITEM_MAP.containsKey(textField) == false)
            return;
        
        long nativePointer = ITEM_MAP.get((Item_)textField);
        TextFieldTextChangedNative(nativePointer);
    }
    
    public void TextFieldUpdatePassword(TextField_ item) {
        if (ITEM_MAP.containsKey(item) == false)
            return;
        
        long nativePointer = ITEM_MAP.get(item);
        TextFieldPasswordPropertyChangedNative(nativePointer, item.IsPassword());
    }
    
    public void ProgressBarValueChanged(ProgressBar_ item) {
        if (ITEM_MAP.containsKey(item) == false)
            return;
        
        long nativePointer = ITEM_MAP.get(item);
        
        ProgressBarValueChanged(nativePointer, item.GetValue());
    }

    /*
        A slider's value changed: UI Automation's value events are raised
        with its new number and text (SliderControl).
    */
    public void SliderChanged(Slider_ item) {
        if (ITEM_MAP.containsKey(item) == false)
            return;

        long nativePointer = ITEM_MAP.get(item);

        SliderValueChangedNative(nativePointer, item.GetValue());
    }
    
    /*
        A tooltip opened: UI Automation's tooltip opened event is raised on
        it, so Narrator reads it, as for a native Windows tooltip.
    */
    public void TooltipOpened(Tooltip_ tooltip) {
        Long nativePointer = ITEM_MAP.get((Item_) tooltip);
        if (nativePointer == null)
            return;

        TooltipOpenedNative(nativePointer);
    }

    /*
        A tooltip is about to close: UI Automation's tooltip closed event is
        raised on it before it leaves the tree.
    */
    public void TooltipClosed(Tooltip_ tooltip) {
        Long nativePointer = ITEM_MAP.get((Item_) tooltip);
        if (nativePointer == null)
            return;

        TooltipClosedNative(nativePointer);
    }

    /*
        A combo box's list opened or closed: UI Automation's expand collapse
        state changes on it, as for a native combo box.
    */
    public void ComboBoxExpandChanged(ComboBox_ box, boolean open) {
        Long nativePointer = ITEM_MAP.get((Item_) box);
        if (nativePointer == null)
            return;

        ComboBoxExpandCollapseNative(nativePointer, open);
    }

    /*
        A color well's color changed: UI Automation's value changes on it,
        giving the new color in words.
    */
    public void ColorWellValueChanged(ColorWell_ well) {
        Long nativePointer = ITEM_MAP.get((Item_) well);
        if (nativePointer == null)
            return;

        ColorWellChangedNative(nativePointer);
    }

    /*
        A calendar changed: its days are refreshed for UI Automation, and the
        focus follows the current day while the calendar has it.
    */
    public void CalendarUpdated(Calendar_ calendar) {
        Long nativePointer = ITEM_MAP.get((Item_) calendar);
        if (nativePointer == null)
            return;

        CalendarChangedNative(nativePointer);
    }

    /*
        A spreadsheet changed: its values, its size, what is on screen or the
        selection. Its cells are read again for UI Automation, and the focus
        follows the current cell while the spreadsheet has it.
    */
    public void SpreadsheetUpdated(Spreadsheet_ sheet) {
        Long nativePointer = ITEM_MAP.get((Item_) sheet);
        if (nativePointer == null)
            return;

        SpreadsheetChangedNative(nativePointer);
    }

    /*
        The words UI Automation gives as an item's help text. A control's
        tooltip words, when its tooltip is on, replace its description, as a
        native Windows control's tooltip is its help text.
    */
    private String GetHelpText(Item_ item) {
        if (item instanceof Control_) {
            Control_ control = (Control_) item;
            if (control.IsTooltipEnabled() && control.HasTooltipContent()) {
                String words = control.GetTooltipWords();
                if (words != null && !words.isEmpty())
                    return words;
            }
        }
        return item.GetDescription();
    }

    // False once Windows.dll turns out not to have LanguageChangedNative.
    private static boolean languagesSupported = true;

    public void NameChanged(Item_ item)
    {
        if (ITEM_MAP.containsKey(item) == false)
            return;
        
        long nativePointer = ITEM_MAP.get(item);
        
        NameChangedNative(nativePointer, item.GetName());
    }
    
    public void DescriptionChanged(Item_ item)
    {
        if (ITEM_MAP.containsKey(item) == false)
            return;
        
        long nativePointer = ITEM_MAP.get(item);
        
        DescriptionChangedNative(nativePointer, GetHelpText(item));
    }
    
    public void LanguageChanged(Item_ item)
    {
        if (ITEM_MAP.containsKey(item) == false)
            return;

        SendLanguage(ITEM_MAP.get(item), AccessibilityLanguage.Get(item));
    }

    /*
        Gives the native item the language its text is in, such as fr-CA,
        or an empty string for the person's own. A Windows.dll older than
        this plugin doesn't have the function; languages are then left out
        rather than stopping the program.
    */
    private void SendLanguage(long nativePointer, String language)
    {
        if (!languagesSupported)
            return;
        try
        {
            LanguageChangedNative(nativePointer, language == null ? "" : language);
        }
        catch (UnsatisfiedLinkError error)
        {
            languagesSupported = false;
        }
    }

    public void BoundsChanged(Item_ item) {}
    
    public boolean OnButtonActivation(Button_ button)
    {
        if (ITEM_MAP.containsKey(button) == false)
            return false;
        
        // Retrieve native pointer for given object
        long nativePointer = ITEM_MAP.get(button);
        
        if (nativePointer == 0)
        {
            return false;
        }
        
        if (button instanceof Tab_)
        {
            // Inform the native layer that the Tab is being selected, unless it's
            // otherwise handled by the system.
            return false;
        }
        else if (button instanceof RadioButton_)
        {
            // Inform the native layer that the RadioButton is being selected,
            // unless it's otherwise handled by the system.
            return false;
        }
        else if (button instanceof ToggleButton_)
        {
            // Inform the native layer that the ToggleButton is being toggled,
            // unless it's otherwise handled by the system.
            return false;
        }
        else if (button instanceof ColorWell_)
        {
            // A color well's element isn't a plain button's (ColorWellControl),
            // and its value tells of its color instead.
            return false;
        }
        else
        {
            // Assume it's a normal button.
            return ButtonInvoked(nativePointer);
        }
    }
    
    public static void ActivateButton(Button_ button)
    {
        // Some additional logic may be needed here for other types.
        button.Activate();
    }
    
    public boolean OnToggleButtonToggle(ToggleButton_ button)
    {
        if (ITEM_MAP.containsKey(button) == false)
            return false;
        
        // Retrieve native pointer for given object
        long nativePointer = ITEM_MAP.get(button);
        
        if (nativePointer == 0)
            return false;
        
        if (button instanceof Tab_)
        {
            // Tabs don't typically implement the toggle provider in UIA.
            return false;
        }
        else if (button instanceof RadioButton_)
        {
            // RadioButtons in UIA explicitly shouldn't support the toggle provider.
            return false;
        }
        else
        {
            return ToggleButtonToggled(nativePointer, button.GetToggleState());
        }
    }
    
    public static void ToggleToggleButton(ToggleButton_ button)
    {
        // Some additional logic may be needed here for different types.
        button.SetToggleState(!button.GetToggleState());
    }
    
    /*
    Used by the native layer. Given a Tree_ object, returns a pointer for the
    selected TreeItem, or 0 if there's no selection.
    */
    public static long GetTreeSelectionPointer(Tree_ tree)
    {
        TreeSelection_ selection = tree.GetSelection();
        Item_ item = selection.GetTreeItem();
        if (item == null)
            return 0;
        
        Long itemPointer = ITEM_MAP.get(item);
        
        if (itemPointer == null)
            return 0;
        else
            return itemPointer;
    }
    
    /*
    Used by the native layer. Given a TreeItem_ object, returns how many items
    are in the set that this TreeItem is in.
    */
    public static int GetTreeItemSetSize(TreeItem_ item)
    {
        TreeItem_ parent = item.GetParentTreeItem();
        if (parent == null)
        {
            Tree_ tree = item.GetTree();
            if (tree == null)
                return 1;
            else
                return tree.GetSize();
        }
        else
        {
            return parent.GetSize();
        }
    }
    
    /*
    Used by the native layer. Given a TreeItem_ object, returns the 1-indexed
    position of that TreeItem within its set.
    */
    public static int GetTreeItemSetPosition(TreeItem_ item)
    {
        Array_ treeItems;
        TreeItem_ parent = item.GetParentTreeItem();
        
        if (parent != null)
            treeItems = parent.Get_Libraries_Interface_Controls_TreeItem__treeItems_();
        else
        {
            Tree_ tree = item.GetTree();
            if (tree != null)
                treeItems = tree.Get_Libraries_Interface_Controls_Tree__treeItems_();
            else
                return 1;
        }
        
        for (int i = 0; i < treeItems.GetSize(); i++)
        {
            if (treeItems.Get(i) == item)
                return i + 1;
        }
        
        return 1;
    }
    
    /*
    Used by the native layer. Given a MenuItem_ object, returns how many items
    are in the set that this MenuItem is in.
    */
    public static int GetMenuItemSetSize(MenuItem_ item)
    {
        MenuItem_ parent = item.GetParentMenu();
        if (parent == null)
        {
            MenuRoot_ root = item.GetMenuRoot();
            if (root == null)
                return 1;
            else
                return root.GetSize();
        }
        else
        {
            return parent.GetSize();
        }
    }
    
    /*
    Used by the native layer. Given a MenuItem_ object, returns the 1-indexed
    position of that MenuItem within its set.
    */
    public static int GetMenuItemSetPosition(MenuItem_ item)
    {
        MenuItem_ parent = item.GetParentMenu();
        
        if (parent != null)
        {
            Array_ menuItems = parent.Get_Libraries_Interface_Controls_MenuItem__menuItems_();
            for (int i = 0; i < menuItems.GetSize(); i++)
            {
                if (menuItems.Get(i) == item)
                    return i + 1;
            }
        }
        else
        {
            MenuRoot_ root = item.GetMenuRoot();
            if (root != null)
            {
                Iterator_ iterator = root.GetIterator();
                int i = 0;
                while (iterator.HasNext())
                {
                    i = i + 1;
                    if (iterator.Next() == item)
                        return i;
                }
            }
        }
        
        return 1;
    }
    
    public static void SetTabSelection(TabPane_ tabs, Tab_ tab) {
        tabs.Select(tab);
    }
    
    /*
    This requests the selected tab from the tab pane and retrieves its pointer.
    */
    public static long GetTabPaneSelectionPointer(TabPane_ tabs) {
        TabPaneSelection_ selection = tabs.GetSelection();
        Item_ item = selection.GetTab();
        if (item == null) {
            return 0;
        }
        Long itemPointer = ITEM_MAP.get(item);
        
        if (itemPointer == null) {
            return 0;
        }
        else {
            return itemPointer;
        }
    }
    
    /*
    Used by the native layer. Returns the index of the column containing the
    provided TreeTableCell. A Spreadsheet's cells aren't items: the native
    layer knows their rows and columns. If the value couldn't be retrieved
    for some reason, this returns -1.
    */
    public static int GetCellColumnIndex(Object_ object)
    {
        if (object instanceof TreeTableCell_)
        {
            TreeTableCell_ cell = (TreeTableCell_)object;
            TreeTableColumn_ column = cell.GetColumn();
            
            if (column != null)
            {
                TreeTable_ treeTable = cell.GetTreeTable();
                if (treeTable != null)
                    return treeTable.GetColumnIndex(column);
            }
        }
        
        // If we can't retrieve the correct position, return -1 to indicate failure.
        return -1;
    }
    
    /*
    Used by the native layer. Returns the index of the row containing a cell
    (its y-index, essentially). The cell given is a TreeTableCell. If the
    value can't be retrieved, this returns -1.
    */
    public static int GetCellRowIndex(Object_ object)
    {
        if (object instanceof TreeTableCell_)
        {
            TreeTableCell_ cell = (TreeTableCell_)object;
            TreeTableColumn_ column = cell.GetColumn();
            
            if (column != null)
            {
                return column.GetCellIndex(cell);
            }
        }
        
        // If we can't retrieve the correct position, return -1 to indicate failure.
        return -1;
    }
    
    /*
    Used by the native layer. Returns the pointer of a TreeTable's cell, or 0.
    A Spreadsheet's cells aren't items (the native layer makes them from
    their rows and columns), so a Spreadsheet gives 0.
    */
    public static long GetTableItem(Object_ object, int row, int column)
    {
        TreeTable_ treeTable = null;
        
        if (object instanceof TreeTable_)
        {
            treeTable = (TreeTable_)object;
        }
        
        Item_ item = null;
        if (treeTable != null)
        {
            item = treeTable.GetCell(row, column);
        }
        
        if (item == null) {
            return 0;
        }
        
        Long itemPointer = ITEM_MAP.get(item);
        
        if (itemPointer == null) {
            return 0;
        }
        else {
            return itemPointer;
        }
    }
    
    
    /*
    Used by the native layer. Returns the total number of columns in a TreeTable
    or Spreadsheet: for a Spreadsheet, the columns shown, its values and the
    blank columns after them. If a TreeTableCell is given, gives information about
    the table structure that contains that cell. If the value can't be retrieved,
    this returns -1.
    */
    public static int GetTableColumnsSize(Object_ object)
    {
        Spreadsheet_ spreadsheet = null;
        TreeTable_ treeTable = null;
        
        if (object instanceof Spreadsheet_)
        {
            spreadsheet = (Spreadsheet_)object;
        }
        else if (object instanceof TreeTable_)
        {
            treeTable = (TreeTable_)object;
        }
        else if (object instanceof TreeTableCell_)
        {
            treeTable = ((TreeTableCell_)object).GetTreeTable();
        }
        
        if (spreadsheet != null)
        {
            return spreadsheet.GetDisplayedColumnSize();
        }
        else if (treeTable != null)
        {
            return treeTable.GetColumnsSize();
        }
        
        // If we can't retrieve the size, return -1 to indicate failure.
        return -1;
    }
    
    /*
    Used by the native layer. Returns the total number of rows in a TreeTable
    or Spreadsheet: for a Spreadsheet, the rows shown, its values and the
    blank rows after them. If a TreeTableCell is given, gives information about
    the table structure that contains that cell. If the value can't be retrieved,
    this returns -1.
    */
    public static int GetTableRowsSize(Object_ object)
    {
        Spreadsheet_ spreadsheet = null;
        TreeTable_ treeTable = null;
        
        if (object instanceof Spreadsheet_)
        {
            spreadsheet = (Spreadsheet_)object;
        }
        else if (object instanceof TreeTable_)
        {
            treeTable = (TreeTable_)object;
        }
        else if (object instanceof TreeTableCell_)
        {
            treeTable = ((TreeTableCell_)object).GetTreeTable();
        }
        
        if (spreadsheet != null)
        {
            return spreadsheet.GetDisplayedRowSize();
        }
        else if (treeTable != null)
        {
            /*
            TO-DO: The TreeTable doesn't currently have a way to calculate its number of rows.
            It's not clear if this should be number of top-most rows, currently visible rows, or all total rows.
            */
            return 0;
        }
        
        // If we can't retrieve the size, return -1 to indicate failure.
        return -1;
    }
    
    /*
    Used by the native layer. Returns the text value of a given cell.
    The cell given is a TreeTableCell.
    If the value can't be retrieved, this returns the empty string.
    */
    public static String GetCellText(Object_ object)
    {
        if (object instanceof TreeTableCell_)
        {
            TreeTableCell_ cell = (TreeTableCell_)object;
            return cell.GetText();
        }
        
        // If we can't retrieve the real text, return the empty string as a default.
        return "";
    }
    
    public static String GetListItemText(Object_ object)
    {
        if (object instanceof ListItem_)
        {
            ListItem_ item = (ListItem_)object;
            return item.GetText();
        }
        
        // If we can't retrieve the real text, return the empty string as a default.
        return "";
    }
    
    public static double[] GetBoundingRectangle(Object_ item)
    {
        // The order of values in the bounding box is left, top, width, height.
        double[] bounds = new double[4];
        
        DesktopDisplay_ display = (DesktopDisplay_)GameStateManager.display;
        
        if (display == null)
        {
            for (int i = 0; i < bounds.length; i++)
                bounds[i] = 0;
            
            return bounds;
        }
        
        double windowX = display.GetDisplayX();
        double windowY = display.GetDisplayY();
        
        /*
        We need to know the height to correct for the difference in y
        direction between Windows and Quorum (0 is at the top in Windows, and
        and the bottom in Quorum).
        */
        double windowHeight = display.GetHeight();
        
        if (item instanceof Item2D_)
        {
            double itemX = ((Item2D_)item).GetScreenX();
            double itemY = (((Item2D_) item).GetScreenY());
            
            if (itemX == Double.NaN)
                itemX = 0;
            
            if (itemY == Double.NaN)
                itemY = 0;
            
            // The size on screen, with the item's scale, such as a shape
            // grown while it has the focus.
            double width = ((Item2D_) item).GetWidth() * ((Item2D_) item).GetScaleX();
            double height = ((Item2D_) item).GetHeight() * ((Item2D_) item).GetScaleY();

            bounds[0] = windowX + itemX;
            bounds[1] = windowY + (windowHeight - (itemY + height));
            bounds[2] = width;
            bounds[3] = height;
        }
        else if (item instanceof Item3D_)
        {
            // The part of the window the item covers, in pixels from the
            // bottom left, viewport included, or undefined if none shows.
            Rectangle_ rectangle = ((Item3D_) item).GetScreenBounds();
            
            if (rectangle == null)
            {
                for (int i = 0; i < bounds.length; i++)
                    bounds[i] = 0;
            }
            else
            {
                bounds[0] = windowX + rectangle.GetX();
                bounds[1] = windowY + (windowHeight - (rectangle.GetY() + rectangle.GetHeight()));
                bounds[2] = rectangle.GetWidth();
                bounds[3] = rectangle.GetHeight();
            }
        }
        else
        {
            // If we don't know what it is, we set the values to 0 to provide a safe default.
            for (int i = 0; i < bounds.length; i++)
                bounds[i] = 0;
        }
        
        return bounds;
    }
    
    /*
        Facts about a Calendar's days for UI Automation (CalendarControl).
        The native side names each day by its day number: days from January
        1, 1970, as CalendarDate's GetDayNumber gives.
    */
    private static quorum.Libraries.System.CalendarDate CalendarDateFromDayNumber(int dayNumber) {
        quorum.Libraries.System.CalendarDate date = new quorum.Libraries.System.CalendarDate();
        date.SetDayNumber(dayNumber);
        return date;
    }

    // The day number of the top left day of the grid.
    public static int GetCalendarFirstShownDay(Object_ object) {
        if (!(object instanceof Calendar_))
            return 0;
        CalendarDate_ date = ((Calendar_) object).GetShownDay(0, 0);
        if (date == null)
            return 0;
        return date.GetDayNumber();
    }

    // The day number of the day the keys are on.
    public static int GetCalendarCurrentDay(Object_ object) {
        if (!(object instanceof Calendar_))
            return 0;
        CalendarDate_ date = ((Calendar_) object).GetCurrentDay();
        if (date == null)
            return 0;
        return date.GetDayNumber();
    }

    // The day number of the chosen day, or the smallest integer when none is.
    public static int GetCalendarChosenDay(Object_ object) {
        if (!(object instanceof Calendar_))
            return Integer.MIN_VALUE;
        CalendarDate_ date = ((Calendar_) object).GetDate();
        if (date == null)
            return Integer.MIN_VALUE;
        return date.GetDayNumber();
    }

    // What a screen reader says for a day.
    public static String GetCalendarDayText(Object_ object, int dayNumber) {
        if (!(object instanceof Calendar_))
            return "";
        // The date in words, and "today": not the calendar's own words for
        // selected and unavailable, which UI Automation already gives through
        // the day's selected and enabled states.
        quorum.Libraries.System.CalendarDate_ date = CalendarDateFromDayNumber(dayNumber);
        if (date == null)
            return "";
        String words = date.ToSpokenText();
        if (words == null)
            return "";
        quorum.Libraries.System.CalendarDate today = new quorum.Libraries.System.CalendarDate();
        today.SetToToday();
        if (today.GetDayNumber() == dayNumber)
            words = words + ", today";
        return words;
    }

    // Whether a day can be chosen.
    public static boolean IsCalendarDayAvailable(Object_ object, int dayNumber) {
        if (!(object instanceof Calendar_))
            return false;
        return ((Calendar_) object).IsAvailable(CalendarDateFromDayNumber(dayNumber));
    }

    /*
        The screen bounds (left, top, width, height) of a day's cell, or of a
        weekday name for row -1. The calendar's parts are drawn, not items,
        so their places come from the calendar's bounds and the sizes it is
        laid out with (Calendar.quorum: 268 by 292 points, a padding of 8,
        cells of 36 and the weekday row of 24, above the six rows of days).
    */
    public static double[] GetCalendarCellBounds(Object_ object, int row, int column) {
        double[] calendarBounds = GetBoundingRectangle(object);
        double[] bounds = new double[4];
        double width = 268;
        double height = 292;
        double padding = 8;
        double cell = 36;
        double weekdayHeight = 24;
        int rows = 6;

        double scaleX = calendarBounds[2] / width;
        double scaleY = calendarBounds[3] / height;

        // Distances from the calendar's bottom, as Quorum places them.
        double bottom;
        double partHeight;
        if (row < 0) {
            bottom = padding + rows * cell;
            partHeight = weekdayHeight;
        } else {
            bottom = padding + (rows - 1 - row) * cell;
            partHeight = cell;
        }

        bounds[0] = calendarBounds[0] + (padding + column * cell) * scaleX;
        bounds[1] = calendarBounds[1] + calendarBounds[3] - (bottom + partHeight) * scaleY;
        bounds[2] = cell * scaleX;
        bounds[3] = partHeight * scaleY;
        return bounds;
    }

    /*
        Facts about a Spreadsheet's cells for UI Automation (SpreadsheetControl).
        The cells aren't items: the native side knows each by its row and
        column, from 0, and asks for it here.
    */

    // The positions in the array GetSpreadsheetState gives.
    private static final int SPREADSHEET_STATE_SIZE = 14;

    /*
        Everything the native side compares after a change, in one call:
        0 the rows shown, 1 the columns shown, 2 to 5 the first and last rows
        and columns on screen, 6 and 7 the current cell's row and column (-1
        when none), 8 the selection's kind, 9 to 12 its first and last rows
        and columns, and 13 whether a cell is being edited (1) or not (0).
    */
    public static int[] GetSpreadsheetState(Object_ object) {
        int[] state = new int[SPREADSHEET_STATE_SIZE];
        state[6] = -1;
        state[7] = -1;
        if (!(object instanceof Spreadsheet_))
            return state;
        Spreadsheet_ sheet = (Spreadsheet_) object;
        state[0] = sheet.GetDisplayedRowSize();
        state[1] = sheet.GetDisplayedColumnSize();
        state[2] = sheet.GetFirstVisibleRow();
        state[3] = sheet.GetLastVisibleRow();
        state[4] = sheet.GetFirstVisibleColumn();
        state[5] = sheet.GetLastVisibleColumn();
        SpreadsheetSelection_ selection = sheet.GetSelection();
        if (selection != null && !selection.IsEmpty()) {
            state[6] = selection.GetRow();
            state[7] = selection.GetColumn();
            state[8] = selection.GetKind();
            state[9] = selection.GetFirstRow();
            state[10] = selection.GetLastRow();
            state[11] = selection.GetFirstColumn();
            state[12] = selection.GetLastColumn();
        }
        state[13] = sheet.IsEditing() ? 1 : 0;
        return state;
    }

    // A cell's text: its value.
    public static String GetSpreadsheetCellText(Object_ object, int row, int column) {
        if (!(object instanceof Spreadsheet_))
            return "";
        String value = ((Spreadsheet_) object).GetText(row, column);
        if (value == null)
            return "";
        return value;
    }

    // What a screen reader says for a cell: its text or "blank".
    public static String GetSpreadsheetCellName(Object_ object, int row, int column) {
        if (!(object instanceof Spreadsheet_))
            return "";
        String value = ((Spreadsheet_) object).GetCellSpokenText(row, column);
        if (value == null)
            return "";
        return value;
    }

    // A column's letters, such as "C".
    public static String GetSpreadsheetColumnLabel(Object_ object, int column) {
        if (!(object instanceof Spreadsheet_))
            return "";
        String value = ((Spreadsheet_) object).GetColumnLabel(column);
        if (value == null)
            return "";
        return value;
    }

    /*
        What a screen reader says in place of a part's role: for a cell, its
        name, such as "C2" (with the range, for the current cell of a range);
        for a row's number (column -1), "row" or "row, selected"; for a
        column's letters (row -1), "column" or "column, selected".
    */
    public static String GetSpreadsheetRoleText(Object_ object, int row, int column) {
        if (!(object instanceof Spreadsheet_))
            return "";
        Spreadsheet_ sheet = (Spreadsheet_) object;
        String value;
        if (row < 0)
            value = sheet.GetColumnHeaderRoleText(column);
        else if (column < 0)
            value = sheet.GetRowHeaderRoleText(row);
        else
            value = sheet.GetCellRoleText(row, column);
        if (value == null)
            return "";
        return value;
    }

    // Whether a cell is in the selection.
    public static boolean IsSpreadsheetCellSelected(Object_ object, int row, int column) {
        if (!(object instanceof Spreadsheet_))
            return false;
        SpreadsheetSelection_ selection = ((Spreadsheet_) object).GetSelection();
        if (selection == null)
            return false;
        return selection.Contains(row, column);
    }

    /*
        The screen bounds (left, top, width, height) of a cell, or of a
        column's letters for row -1, or of a row's number for column -1. The
        spreadsheet gives its cells' places in pixels from the left of the
        spreadsheet and the top of the area that shows cells, after scrolling.
    */
    public static double[] GetSpreadsheetCellBounds(Object_ object, int row, int column) {
        double[] bounds = new double[4];
        if (!(object instanceof Spreadsheet_))
            return bounds;
        Spreadsheet_ sheet = (Spreadsheet_) object;
        double[] sheetBounds = GetBoundingRectangle(object);
        double viewTop = sheetBounds[1];
        Control_ region = sheet.GetScrollableRegion();
        if (region != null) {
            double[] regionBounds = GetBoundingRectangle(region);
            viewTop = regionBounds[1];
        }

        if (column < 0) {
            bounds[0] = sheetBounds[0];
            bounds[2] = sheet.GetRowLabelWidthInPixels();
        } else {
            bounds[0] = sheetBounds[0] + sheet.GetCellLeft(column);
            bounds[2] = sheet.GetColumnWidthInPixels(column);
        }

        if (row < 0) {
            bounds[1] = viewTop;
            bounds[3] = sheet.GetHeaderHeightInPixels();
        } else {
            bounds[1] = viewTop + sheet.GetCellTop(row);
            bounds[3] = sheet.GetRowHeightInPixels();
        }
        return bounds;
    }

    // Moves the current cell, as the arrow keys do; with extend, the
    // selection grows from its anchor, as Shift with an arrow key does.
    public static void MoveSpreadsheetTo(Object_ object, int row, int column, boolean extend) {
        if (!(object instanceof Spreadsheet_))
            return;
        ((Spreadsheet_) object).MoveTo(row, column, extend);
    }

    // Sets a cell's text as typing does, so it can be undone.
    public static void SetSpreadsheetCellText(Object_ object, int row, int column, String value) {
        if (!(object instanceof Spreadsheet_))
            return;
        if (value == null)
            value = "";
        ((Spreadsheet_) object).SetTextAsUser(row, column, value);
    }

    public static double[] GetTextBoundingRectangle(Object_ object, int startIndex, int endIndex)
    {
        // The order of values in the bounding box is left, top, width, height.
        double[] bounds = new double[4];
        
//        DesktopDisplay_ display = (DesktopDisplay_)GameStateManager.display;
//        
//        if (display == null)
//        {
//            for (int i = 0; i < bounds.length; i++)
//                bounds[i] = 0;
//            
//            return bounds;
//        }
//        
//        double windowX = display.GetDisplayX();
//        double windowY = display.GetDisplayY();
//        
//        /*
//        We need to know the height to correct for the difference in y
//        direction between Windows and Quorum (0 is at the top in Windows, and
//        and the bottom in Quorum).
//        */
//        double windowHeight = display.GetHeight();
//        
//        if (object instanceof TextBox_)
//        {
//            TextBox_ textBox = (TextBox_)object;
//            Rectangle_ rectangle = textBox.GetTextBoundingBox(startIndex, endIndex);
//            
//            double itemX = ((Item2D_)item).GetScreenX();
//            double itemY = (((Item2D_) item).GetScreenY());
//            
//            if (itemX == Double.NaN)
//                itemX = 0;
//            
//            if (itemY == Double.NaN)
//                itemY = 0;
//            
//            bounds[0] = windowX + itemX;
//            bounds[1] = windowY + (windowHeight - (itemY + ((Item2D_) item).GetHeight()));
//            bounds[2] = ((Item2D_) item).GetWidth();
//            bounds[3] = ((Item2D_) item).GetHeight();
//        }
//        else if (item instanceof Item3D_)
//        {
//            // This is only a place holder, to place a small box roughly at the
//            // center of a 3D object in the screen. To calculate this correctly,
//            // check how we calculate mouse input detection for 3D objects.
//            
//            Rectangle_ rectangle = ((Item3D_) item).GetScreenBounds();
//            
//            bounds[0] = windowX + rectangle.GetX();
//            bounds[1] = windowY + (windowHeight - (rectangle.GetY() + rectangle.GetHeight()));
//            bounds[2] = rectangle.GetWidth();
//            bounds[3] = rectangle.GetHeight();
//        }
//        else
//        {
//            // If we don't know what it is, we set the values to 0 to provide a safe default.
//            for (int i = 0; i < bounds.length; i++)
//                bounds[i] = 0;
//        }
        
        return bounds;
    }
    
    public static void PauseEventPolling()
    {
        ((quorum.Libraries.Game.DesktopDisplay)GameStateManager.display).plugin_.PauseEventPolling();
    }
    
    public static boolean IsErrorAtIndex(TextBox_ textBox, int index)
    {
        Array_ array = textBox.GetTextStylesAtIndex(index);
        for (int i = 0; i < array.GetSize(); i++)
        {
            TextHighlight_ highlight = ((TextStyle_)array.Get(i)).GetHighlight();
            if (highlight != null && highlight.IsError())
                return true;
        }
            
        return false;
    }
    
    public static boolean IsIndexAtEndOfLine(TextBox_ textBox, int globalIndex)
    {
        int line = textBox.GetLineIndexOfCharacter(globalIndex);
        int lineIndex = globalIndex - textBox.GetIndexOfLine(line);
        String text = textBox.GetLine(line);
        String separator = textBox.GetLineSeparator();
        
        return lineIndex == (text.length() - separator.length()) && text.endsWith(separator);
    }


    /*
        Rich text, for the Windows text providers (TextRangeProvider.cpp).
        These read the structure a TextBox gives in GetAccessibleStructure:
        a plain TextBox gives none, and the native side then behaves as it
        always has. The kind numbers are the constants in
        Libraries.Interface.Accessibility.TextRange, and the style bits are
        the TextStyleFlags in TextControlBase.h; both sides must match.
    */
    private static final int KIND_HEADING = 0;
    private static final int KIND_PARAGRAPH = 1;
    private static final int KIND_QUOTE = 2;
    private static final int KIND_CODE_BLOCK = 3;
    private static final int KIND_LIST_ITEM = 5;
    private static final int KIND_LINK = 6;
    private static final int KIND_STRONG = 7;
    private static final int KIND_EMPHASIS = 8;
    private static final int KIND_UNDERLINE = 9;
    private static final int KIND_STRIKE_THROUGH = 10;
    private static final int KIND_CODE = 11;
    private static final int KIND_SUPERSCRIPT = 12;
    private static final int KIND_SUBSCRIPT = 13;
    private static final int KIND_PICTURE = 14;
    private static final int KIND_LANGUAGE = 15;
    private static final int KIND_CELL = 18;
    private static final int KIND_HEADER_CELL = 19;

    private static final int STYLE_STRONG = 1;
    private static final int STYLE_EMPHASIS = 2;
    private static final int STYLE_UNDERLINE = 4;
    private static final int STYLE_STRIKE_THROUGH = 8;
    private static final int STYLE_SUPERSCRIPT = 16;
    private static final int STYLE_SUBSCRIPT = 32;
    private static final int STYLE_CODE = 64;
    private static final int STYLE_LINK = 128;
    private static final int STYLE_QUOTE = 256;
    private static final int STYLE_CODE_BLOCK = 512;
    private static final int STYLE_LIST_ITEM = 1024;
    private static final int STYLE_ORDERED_LIST_ITEM = 2048;
    private static final int STYLE_PICTURE = 4096;
    private static final int STYLE_HEADER_CELL = 8192;

    /*
        Ranges are only read this far when finding the rectangles a range
        of text is drawn in, so a screen reader asking for the whole of a
        long document doesn't stall the game.
    */
    private static final int MAXIMUM_BOUNDS_CHARACTERS = 10000;

    /*
        Returns the ranges that hold a character, outermost first, or an
        empty array when the box has no structure.
    */
    private static TextRange_[] GetTextBoxRangesAt(TextBox_ box, int index)
    {
        TextStructure_ structure = box.GetAccessibleStructure();
        if (structure == null)
            return new TextRange_[0];

        Array_ array = structure.GetRangesAt(index);
        if (array == null)
            return new TextRange_[0];

        TextRange_[] ranges = new TextRange_[array.GetSize()];
        for (int i = 0; i < ranges.length; i++)
            ranges[i] = (TextRange_)array.Get(i);
        return ranges;
    }

    public static boolean HasTextBoxStructure(TextBox_ box)
    {
        return box.GetAccessibleStructure() != null;
    }

    /*
        Returns the style bits (TextStyleFlags) of the ranges that hold a
        character.
    */
    public static int GetTextBoxStyleFlags(TextBox_ box, int index)
    {
        int flags = 0;
        for (TextRange_ range : GetTextBoxRangesAt(box, index))
        {
            switch (range.GetKind())
            {
                case KIND_STRONG: flags |= STYLE_STRONG; break;
                case KIND_EMPHASIS: flags |= STYLE_EMPHASIS; break;
                case KIND_UNDERLINE: flags |= STYLE_UNDERLINE; break;
                case KIND_STRIKE_THROUGH: flags |= STYLE_STRIKE_THROUGH; break;
                case KIND_SUPERSCRIPT: flags |= STYLE_SUPERSCRIPT; break;
                case KIND_SUBSCRIPT: flags |= STYLE_SUBSCRIPT; break;
                case KIND_CODE: flags |= STYLE_CODE; break;
                case KIND_LINK: flags |= STYLE_LINK; break;
                case KIND_QUOTE: flags |= STYLE_QUOTE; break;
                case KIND_CODE_BLOCK: flags |= STYLE_CODE_BLOCK; break;
                case KIND_PICTURE: flags |= STYLE_PICTURE; break;
                case KIND_HEADER_CELL: flags |= STYLE_HEADER_CELL; break;
                case KIND_LIST_ITEM:
                    flags |= STYLE_LIST_ITEM;
                    if (range.IsOrdered())
                        flags |= STYLE_ORDERED_LIST_ITEM;
                    break;
                default: break;
            }
        }
        return flags;
    }

    /*
        Returns the level, 1 to 6, of the heading that holds a character, or
        0 if it isn't in a heading.
    */
    public static int GetTextBoxHeadingLevel(TextBox_ box, int index)
    {
        int level = 0;
        for (TextRange_ range : GetTextBoxRangesAt(box, index))
        {
            if (range.GetKind() == KIND_HEADING)
                level = range.GetLevel();
        }
        return level;
    }

    /*
        Returns the language tag, such as "fr" or "en-US", of the innermost
        language range that holds a character, or "" if there is none.
    */
    public static String GetTextBoxLanguage(TextBox_ box, int index)
    {
        String language = "";
        for (TextRange_ range : GetTextBoxRangesAt(box, index))
        {
            if (range.GetKind() == KIND_LANGUAGE && range.GetLanguage() != null)
                language = range.GetLanguage();
        }
        return language;
    }

    public static int GetTextBoxBoundaryAfter(TextBox_ box, int index)
    {
        TextStructure_ structure = box.GetAccessibleStructure();
        if (structure == null)
            return -1;
        return structure.GetBoundaryAfter(index);
    }

    public static int GetTextBoxBoundaryBefore(TextBox_ box, int index)
    {
        TextStructure_ structure = box.GetAccessibleStructure();
        if (structure == null)
            return -1;
        return structure.GetBoundaryBefore(index);
    }

    /*
        Returns 1 if a block (a heading, paragraph, quote, code block, list
        item or table cell) starts at a character, 0 if not, and -1 if the
        box has no structure, so the native side uses its lines instead.
    */
    public static int IsTextBoxBlockStart(TextBox_ box, int index)
    {
        if (box.GetAccessibleStructure() == null)
            return -1;
        if (index <= 0)
            return 1;

        for (TextRange_ range : GetTextBoxRangesAt(box, index))
        {
            int kind = range.GetKind();
            boolean block = kind == KIND_HEADING || kind == KIND_PARAGRAPH || kind == KIND_QUOTE
                || kind == KIND_CODE_BLOCK || kind == KIND_LIST_ITEM || kind == KIND_CELL
                || kind == KIND_HEADER_CELL;
            if (block && range.GetStart() == index)
                return 1;
        }
        return 0;
    }

    /*
        Returns 1 if a character is the first on a line as drawn, 0 if not,
        and -1 if the box has no structure. A rich text box wraps its own
        text, and the lines a TextBox knows about are its blocks, so the
        lines on screen are found from where the characters are drawn.
    */
    public static int IsTextBoxLineStart(TextBox_ box, int index)
    {
        if (box.GetAccessibleStructure() == null)
            return -1;
        if (index <= 0)
            return 1;
        return box.GetCharacterY(index) != box.GetCharacterY(index - 1) ? 1 : 0;
    }

    /*
        Returns the start and end of the innermost link that holds a
        character, or null if it isn't in a link.
    */
    public static int[] GetTextBoxLinkRange(TextBox_ box, int index)
    {
        int[] result = null;
        for (TextRange_ range : GetTextBoxRangesAt(box, index))
        {
            if (range.GetKind() == KIND_LINK)
                result = new int[] {range.GetStart(), range.GetEnd()};
        }
        return result;
    }

    public static boolean IsTextBoxReadOnly(TextBox_ box)
    {
        return box.IsEditable() == false;
    }

    /*
        Returns the rectangles a range of text is drawn in on the screen,
        one for each line it is drawn on that shows in the box: four numbers
        each, left, top, width and height, in screen pixels as in
        GetBoundingRectangle. A line is the characters that share a y
        position. Each line is as tall as the box's line height, which is
        exact for plain text and close for rich text, whose lines can be
        taller.
    */
    public static double[] GetTextBoxRangeBounds(TextBox_ box, int start, int end)
    {
        DesktopDisplay_ display = (DesktopDisplay_)GameStateManager.display;
        if (display == null || start < 0 || end <= start)
            return new double[0];

        int size = box.GetSize();
        if (end > size)
            end = size;
        if (end - start > MAXIMUM_BOUNDS_CHARACTERS)
            end = start + MAXIMUM_BOUNDS_CHARACTERS;
        if (end <= start)
            return new double[0];

        double windowX = display.GetDisplayX();
        double windowY = display.GetDisplayY();
        double windowHeight = display.GetHeight();
        double boxX = box.GetScreenX();
        double boxY = box.GetScreenY();
        double boxHeight = box.GetHeight();
        double lineHeight = box.GetLineHeight();

        java.util.ArrayList<Double> values = new java.util.ArrayList<>();
        int lineStart = start;
        double lineY = box.GetCharacterY(start);
        for (int i = start + 1; i <= end; i++)
        {
            double y = i < end ? box.GetCharacterY(i) : Double.NaN;
            if (i < end && y == lineY)
                continue;

            // The line is lineStart to i. Its right edge is where the next
            // character starts if that is on the same line. Otherwise the
            // last character's width isn't known, and half the line height
            // stands in for it.
            double left = box.GetCharacterX(lineStart);
            double right;
            if (i == end && i < size && box.GetCharacterY(i) == lineY)
                right = box.GetCharacterX(i);
            else
                right = box.GetCharacterX(i - 1) + lineHeight / 2;

            // Only the part shown in the box.
            if (lineY >= 0 && lineY <= boxHeight)
            {
                double bottom = boxY + lineY;
                values.add(windowX + boxX + left);
                values.add(windowY + (windowHeight - (bottom + lineHeight)));
                values.add(Math.max(right - left, 1));
                values.add(lineHeight);
            }

            lineStart = i;
            lineY = y;
        }

        double[] bounds = new double[values.size()];
        for (int i = 0; i < bounds.length; i++)
            bounds[i] = values.get(i);
        return bounds;
    }
}
