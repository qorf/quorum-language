package plugins.quorum.Libraries.Interface.Accessibility;

import java.util.ArrayList;
import java.util.HashMap;
import java.util.HashSet;
import java.util.IdentityHashMap;
import java.util.LinkedHashMap;
import java.util.Map;
import java.util.concurrent.ConcurrentLinkedQueue;
import java.util.logging.Level;
import java.util.logging.Logger;

import org.lwjgl.glfw.GLFW;
import org.lwjgl.glfw.GLFWNativeCocoa;
import plugins.quorum.Libraries.Game.DesktopDisplay;
import plugins.quorum.Libraries.Game.GameStateManager;
import plugins.quorum.Libraries.Interface.Accessibility.AccessKitBinding.*;
import plugins.quorum.Libraries.Interface.Accessibility.AccessKitBinding.Tree;
import plugins.quorum.Libraries.Interface.Accessibility.accesskit.*;
import quorum.Libraries.Containers.Array_;
import quorum.Libraries.Containers.Iterator_;
import quorum.Libraries.Interface.Controls.*;
import quorum.Libraries.Interface.Events.ControlActivationEvent_;
import quorum.Libraries.Interface.Events.FocusEvent_;
import quorum.Libraries.Interface.Events.MenuChangeEvent_;
import quorum.Libraries.Interface.Events.ProgressBarValueChangedEvent_;
import quorum.Libraries.Interface.Events.SelectionEvent_;
import quorum.Libraries.Interface.Events.TextChangeEvent_;
import quorum.Libraries.Interface.Events.TreeChangeEvent_;
import quorum.Libraries.Interface.Events.TreeTableChangeEvent_;
import quorum.Libraries.Interface.Events.WindowFocusEvent_;
import quorum.Libraries.Interface.Item3D_;
import quorum.Libraries.Interface.Item_;
import quorum.Libraries.Interface.Selections.ListSelection_;
import quorum.Libraries.Interface.Selections.TextBoxSelection_;
import quorum.Libraries.Interface.Selections.TreeSelection_;
import quorum.Libraries.Interface.Selections.TextFieldSelection_;
import quorum.Libraries.Language.Object_;

/**
 *
 * @author andreasstefik
 */
public class MacAccessibility {
    public java.lang.Object me_ = null;
    private MacosSubclassingAdapter adapter;
    private final RootItemKit root = new RootItemKit();
    private final HashMap<NodeId, ItemKit> items = new HashMap<NodeId, ItemKit>();

    // Each item's kit, found by the item itself (not its hash code).
    private final IdentityHashMap<Item_, ItemKit> kitsByItem = new IdentityHashMap<Item_, ItemKit>();

    // Two live regions for Notify, used in turn (see AnnouncerKit).
    private final AnnouncerKit[] announcers = { new AnnouncerKit(2), new AnnouncerKit(3) };
    private int currentAnnouncer = 0;

    private NodeId focus = root.GetNodeID();
    private final HashSet<NodeId> dirtyNodes = new HashSet<NodeId>();
    // True once AccessKit asked for the update NativeUpdate offered.
    private boolean updateSupplied = false;
    // How many times one update builds the nodes marked while it was built.
    private static final int MAX_BUILD_ROUNDS = 8;

    // The kit of the control whose tooltip shows, which names the
    // tooltip's node as describing it, or null.
    private ItemKit tooltipOwner = null;

    // The node AccessKit's focus was last set to: focus's kit's
    // GetFocusTarget, which is focus itself unless a kit moves it inside.
    private NodeId sentFocus = null;

    // Checks each update against AccessKit's rules and logs one that breaks
    // them, before AccessKit stops the app over it (UpdateCheck).
    private final UpdateCheck updateCheck = new UpdateCheck();
    private final UpdateCheck.Describer describer = new UpdateCheck.Describer() {
        @Override
        public String Describe(long id) {
            return DescribeNode(id);
        }

        @Override
        public String DescribeFocus() {
            return MacAccessibility.this.DescribeFocus();
        }
    };
    private boolean isFocusDirty = false;

    // Kits whose children all need rebuilding (a tab's siblings, when it is selected).
    private final HashSet<NodeId> refreshChildren = new HashSet<NodeId>();

    // The item Select last reported, so it is rebuilt when the selection moves on.
    private Item_ lastSelected = null;

    // True until a whole tree has reached AccessKit. If building the first
    // tree fails, AccessKit keeps an empty placeholder and won't ask again,
    // and it ends the program unless the next update carries a tree with a
    // root: BuildFullTree then sends the root alone and leaves this set.
    private boolean needsFullTree = true;

    /*
        VoiceOver's requests, queued by the ActionHandler while AppKit
        answers VoiceOver (AccessKit may have its tree borrowed then), and
        carried out at the start of NativeUpdate, where changing Quorum's
        items, and so the tree, is safe.
    */
    private final ConcurrentLinkedQueue<ActionRequest> pendingActions = new ConcurrentLinkedQueue<ActionRequest>();

    // Whether the window has the focus, as last told to AccessKit.
    private boolean windowFocused = false;

    // The kits of items in 3D scenes, which NativeUpdate checks a few times
    // a second, the focused one every frame (Item3DKit.HasChanged), and
    // when it last checked them all.
    private final ArrayList<Item3DKit> kits3D = new ArrayList<Item3DKit>();
    private long lastCheck3D = 0;
    private static final long CHECK_3D_MILLISECONDS = 100;
    // TEMPORARY, for logging the camera speech.
    private String lastFocusNote = null;
    private boolean warned3D = false;
    private boolean warnedDetached = false;
    // Whether a failed whole tree was logged; reset when one is built.
    private boolean warnedFullTree = false;

    public MacAccessibility() {
        items.put(root.GetNodeID(), root);
        for (AnnouncerKit announcer : announcers) {
            items.put(announcer.GetNodeID(), announcer);
            root.AddChild(announcer);
        }

        // AccessKit's natives are in Mac.so, which Game.java loads before
        // DesktopApplication makes this, so there is nothing to load here.
        long handle = GLFWNativeCocoa.glfwGetCocoaWindow(DesktopDisplay.window);
        adapter = MacosSubclassingAdapter.forWindow(handle, new ActivationHandler() {
            @Override
            public TreeUpdate requestInitialTree() {
                TreeUpdate update = BuildFullTree();
                // AccessKit starts a new tree from this update.
                updateCheck.Reset();
                updateCheck.Check(update, true, describer);
                return update;
            }
        }, new ActionHandler() {
            @Override
            public void requestAction(ActionRequest request) {
                // Only queued: see pendingActions.
                pendingActions.add(request);
            }
        });
        // AccessKit assumes the window isn't focused until told;
        // WindowFocusChanged and CheckWindowFocus keep it up to date.
        SetWindowFocus(IsWindowFocused());
    }

    private static boolean IsWindowFocused() {
        return GLFW.glfwGetWindowAttrib(DesktopDisplay.window, GLFW.GLFW_FOCUSED) == GLFW.GLFW_TRUE;
    }

    private void SetWindowFocus(boolean focused) {
        windowFocused = focused;
        adapter.updateViewFocusState(focused);
    }

    /*
        GLFW's focus event reaches WindowFocusChanged through GameInput and
        the game's Accessibility. If one is ever missed (for example while
        the game has no Accessibility yet), AccessKit would keep thinking
        the window has no focus, and no element would be keyboard focused.
        GLFW's own flag is cheap to read, so each update checks it.
    */
    private void CheckWindowFocus() {
        boolean focused = IsWindowFocused();
        if (focused != windowFocused) {
            SetWindowFocus(focused);
        }
    }

    private ItemKit GetKit(Item_ item) {
        if (item == null) {
            return null;
        }
        return kitsByItem.get(item);
    }

    /*
        A kit's node, or, if building it fails, a plain node with the kit's
        role and children. One broken node then can't stop every update
        (an update that throws reaches AccessKit as nothing at all), and
        the children stay listed, which AccessKit requires. A LinkageError,
        such as an AbstractMethodError, means the item's class was compiled
        against an older standard library; it is caught for the same reason.
    */
    private static Node SafeBuild(ItemKit kit) {
        try {
            Node node = kit.BuildNode();
            if (node != null) {
                return node;
            }
        } catch (RuntimeException | LinkageError error) {
            WarnOnce("Building an accessibility node failed: " + kit.getClass().getSimpleName(), error);
        }
        return kit.BuildFallbackNode();
    }

    // The failures already logged (WarnOnce), and whether a LinkageError was.
    private static final HashSet<String> warnedFailures = new HashSet<String>();
    private static boolean warnedLinkage = false;

    /*
        Logs a failure the first time it happens. Nodes are rebuilt often,
        so the same failure would otherwise be logged on every update. A
        LinkageError is logged only once in all: it means the program was
        compiled against an older standard library, so every item of its
        own classes fails the same way until it is rebuilt.
    */
    private static void WarnOnce(String what, Throwable error) {
        Logger logger = Logger.getLogger(MacAccessibility.class.getName());
        if (error instanceof LinkageError) {
            if (!warnedLinkage) {
                warnedLinkage = true;
                logger.log(Level.WARNING, what + ". The program was compiled against an older standard"
                    + " library; rebuild it with Clean and Build. Later failures like this are not logged.", error);
            }
            return;
        }
        if (warnedFailures.add(what + ": " + error)) {
            logger.log(Level.WARNING, what + ". Later failures like this are not logged.", error);
        }
    }

    /*
        A kit's node, as SafeBuild makes it, with its node id as its author
        id, and the kit's extras sent (MacAccessibilityExtras). A failure in
        the extras costs only the extras.
    */
    private static Node BuildNode(ItemKit kit) {
        Node node = Identify(kit.GetNodeID(), SafeBuild(kit));
        try {
            kit.SendExtras();
        } catch (RuntimeException | LinkageError error) {
            WarnOnce("Sending VoiceOver extras failed: " + kit.getClass().getSimpleName(), error);
        }
        return node;
    }

    /*
        Gives a node its id, in decimal, as its author id. AccessKit hands
        it to VoiceOver as the element's identifier, which is how Mac.so
        finds the element (MacAccessibilityExtras).
    */
    private static Node Identify(NodeId id, Node node) {
        node.setAuthorId(Long.toUnsignedString(id.value));
        return node;
    }

    private static void Traverse(ItemKit itemKit, final TreeUpdate update) {
        update.add(itemKit.GetNodeID(), BuildNode(itemKit));
        for (ItemKit child : itemKit.GetChildrenCopy()) {
            Traverse(child, update);
        }
        for (NodeId child : itemKit.GetInternalChildren()) {
            update.add(child, Identify(child, itemKit.BuildInternalChild(child)));
        }
    }

    /*
        The whole tree, with its root. AccessKit ends the program if the
        first tree it gets has no root, so this never fails: if building
        the tree throws, it gives a tree of the root alone, logs why once,
        and leaves needsFullTree set, so the next update tries again.
    */
    private TreeUpdate BuildFullTree() {
        // VoiceOver can ask for the tree outside NativeUpdate, so a focus
        // left under a removed item (DropDetachedFocus) is checked here too.
        ItemKit focusedKit = items.get(focus);
        NodeId target = focusedKit != null && IsAttached(focusedKit) ? FocusTarget() : root.GetNodeID();
        TreeUpdate update = TreeUpdate.withFocus(target);
        try {
            Traverse(root, update);
            update.setTree(new Tree(root.GetNodeID()));
            sentFocus = target;
            needsFullTree = false;
            warnedFullTree = false;
            return update;
        } catch (RuntimeException | LinkageError error) {
            update.drop();
            if (!warnedFullTree) {
                warnedFullTree = true;
                Logger.getLogger(MacAccessibility.class.getName()).log(Level.WARNING,
                    "Building the accessibility tree failed; VoiceOver gets only the window until it succeeds.", error);
            }
            needsFullTree = true;
            return BuildRootOnlyTree();
        }
    }

    /*
        A tree of the root alone, with the focus on it, for when the whole
        tree can't be built. The root's node lists no children, since none
        of them are in the update.
    */
    private TreeUpdate BuildRootOnlyTree() {
        NodeId rootID = root.GetNodeID();
        TreeUpdate update = TreeUpdate.withFocus(rootID);
        update.add(rootID, Identify(rootID, new Node(root.GetRole())));
        update.setTree(new Tree(rootID));
        sentFocus = rootID;
        return update;
    }

    private void SetItemToDirty(Item_ item) {
        ItemKit kit = GetKit(item);
        if(kit != null) {
            dirtyNodes.add(kit.GetNodeID());
        }
    }

    // Rebuilds every child of this item's kit, on the next update.
    private void SetChildrenToDirty(ItemKit kit) {
        if (kit != null) {
            refreshChildren.add(kit.GetNodeID());
        }
    }

    public void  NameChanged(Item_ item) {
        SetItemToDirty(item);
    }

    public void  DescriptionChanged(Item_ item) {
        SetItemToDirty(item);
    }

    public void  LanguageChanged(Item_ item) {
        SetItemToDirty(item);
    }

    public void  BoundsChanged(Item_ item) {
        SetItemToDirty(item);
    }

    public void  TextFieldUpdatePassword(TextField_ item) {
        SetItemToDirty(item);
    }

    /*
        Carries out VoiceOver's queued requests. A request for a node that
        is gone is dropped. Quorum's usual events (focus, selection, text,
        toggles, trees opening) then mark what changed; the target is
        rebuilt too, for what no event reports (a list row opened by its
        list's behavior).
    */
    private void RunPendingActions() {
        ActionRequest request = pendingActions.poll();
        while (request != null) {
            ItemKit kit = items.get(request.target);
            if (kit != null && request.action != null) {
                try {
                    kit.DoAction(request);
                    if (items.containsKey(request.target)) {
                        dirtyNodes.add(request.target);
                    }
                } catch (RuntimeException error) {
                    Logger.getLogger(MacAccessibility.class.getName()).log(Level.WARNING,
                        "A VoiceOver action failed: " + request.action, error);
                }
            } else if (request.action != null) {
                // An internal child's id is (kit id << 32) | number: the kit
                // that holds it carries out the request (a calendar's day).
                NodeId ownerID = new NodeId(request.target.value >>> 32);
                ItemKit owner = items.get(ownerID);
                if (owner != null) {
                    try {
                        owner.DoInternalChildAction(request);
                        if (items.containsKey(ownerID)) {
                            dirtyNodes.add(ownerID);
                        }
                    } catch (RuntimeException error) {
                        Logger.getLogger(MacAccessibility.class.getName()).log(Level.WARNING,
                            "A VoiceOver action failed: " + request.action, error);
                    }
                }
            }
            request = pendingActions.poll();
        }
    }

    /*
        Checks the 3D items' bounds, names, descriptions and cursors, once
        AccessKit has a tree, and rebuilds the ones that changed
        (Item3DKit): the focused item every frame, the others at most 10
        times a second. This runs after the game's update (Game:ContinueGame
        calls Accessibility:Update after UpdateAll, Update and the cameras),
        so the bounds use this frame's cursor and camera, the ones about to
        be drawn.
    */
    private void Check3DItems() {
        if (needsFullTree || kits3D.isEmpty()) {
            return;
        }
        ItemKit focusedKit = items.get(focus);
        Item3DKit focused3D = focusedKit instanceof Item3DKit ? (Item3DKit) focusedKit : null;
        // TEMPORARY logging for the camera speech: which kit has the focus.
        String focusNote = focusedKit == null ? "none" : focusedKit.getClass().getSimpleName()
            + (focusedKit.GetItem() == null ? "" : " '" + focusedKit.GetItem().GetName() + "'");
        if (!focusNote.equals(lastFocusNote)) {
            lastFocusNote = focusNote;
            UpdateCheck.Log("Check3DItems: focused kit " + focusNote);
        }
        long time = System.currentTimeMillis();
        if (time - lastCheck3D < CHECK_3D_MILLISECONDS) {
            if (focused3D != null) {
                Check3DItem(focused3D, true);
            }
            return;
        }
        lastCheck3D = time;
        for (Item3DKit kit : kits3D) {
            Check3DItem(kit, kit == focused3D);
        }
    }

    private void Check3DItem(Item3DKit kit, boolean focused) {
        try {
            if (kit.HasChanged(focused)) {
                dirtyNodes.add(kit.GetNodeID());
                // No notice while an item moves: a layout change every frame
                // made VoiceOver jump between the window, the tab and the
                // item, and start speaking over and over. Where a move ends,
                // such as the scene editor's arrow keys coming up, the focus
                // goes to a view cue, which VoiceOver reads and draws its box
                // on. The node is still rebuilt, so its box stays current.
            }
        } catch (RuntimeException error) {
            if (!warned3D) {
                warned3D = true;
                Logger.getLogger(MacAccessibility.class.getName()).log(Level.WARNING,
                    "Checking a 3D item's bounds failed; further failures are not logged.", error);
            }
        }
    }

    /*
        Where AccessKit's focus goes: the focused kit's GetFocusTarget, or,
        while the focused item has an active part (Item:GetActiveDescendant,
        such as a combo box's highlighted row, a color square's slider or a
        group's selected swatch), that part's node. VoiceOver then reads the
        part as the keys move it, while Quorum's focus stays where it is.
        This is asked every update, so a new active part needs no event.
    */
    private NodeId FocusTarget() {
        ItemKit kit = items.get(focus);
        if (kit == null) {
            return focus;
        }
        ItemKit active = GetActiveKit(kit, false);
        return active != null ? active.GetFocusTarget() : kit.GetFocusTarget();
    }

    /*
        The kit of the active part of a kit's item, or null if it has none
        or the part's kit doesn't hang from the root. With add, a part with
        no kit yet gets one (NativeAdd), which marks it and its parent to be
        built in the coming update, so its node is in the tree by the time
        the focus names it. Only NativeUpdate adds, before any update is
        built; while one is built, a part with no kit is left alone.
    */
    private ItemKit GetActiveKit(ItemKit kit, boolean add) {
        Item_ item = kit.GetItem();
        if (item == null) {
            return null;
        }
        Item_ active = item.GetActiveDescendant();
        if (active == null || active == item) {
            return null;
        }
        ItemKit activeKit = GetKit(active);
        if (activeKit == null && add && NativeAdd(active)) {
            activeKit = GetKit(active);
        }
        if (activeKit == null || activeKit == kit || !IsAttached(activeKit)) {
            return null;
        }
        return activeKit;
    }

    /*
        Makes sure the focused item's active part, if any, has a node before
        the focus is worked out (GetActiveKit). A part whose kit was just
        made is built in the coming update with its parent.
    */
    private void PrepareActivePart() {
        ItemKit kit = items.get(focus);
        if (kit != null) {
            GetActiveKit(kit, true);
        }
    }

    /*
        True if this kit hangs from the root. A kit whose parent (or one of
        its parents) was removed is gone from AccessKit's tree too, and an
        update that names it stops the app (accesskit_consumer's "neither
        in the current tree nor a child of another node").
    */
    private boolean IsAttached(ItemKit kit) {
        ItemKit current = kit;
        while (current != null) {
            if (current == root) {
                return true;
            }
            current = current.GetParent();
        }
        return false;
    }

    // Says once which kit was left behind, so its cause can be found.
    private void WarnDetached(ItemKit kit) {
        if (warnedDetached) {
            return;
        }
        warnedDetached = true;
        Item_ item = kit.GetItem();
        String what = item == null ? kit.getClass().getSimpleName()
                : kit.getClass().getSimpleName() + " for " + item.getClass().getName() + " \"" + item.GetName() + "\"";
        Logger.getLogger(MacAccessibility.class.getName()).log(Level.WARNING,
            "Skipped a node left behind after its parent was removed: " + what
            + ". Further ones are not logged.");
    }

    /*
        NativeRemove takes only the removed item's own kit out of items: the
        kits under it stay, but their nodes leave AccessKit's tree with it.
        If Quorum's focus was on one of them, such as a row of a Projects
        tree folder that Studio rebuilds while a build writes files, the
        focus would name a node AccessKit no longer has, which stops the
        app (accesskit_consumer: "Focused ID ... is not in the node list").
        So the focus falls back to the root, as NativeRemove does for the
        removed item itself, and RestoreFocus moves it back once Quorum's
        focus has a node again.
    */
    private void DropDetachedFocus() {
        ItemKit kit = items.get(focus);
        if (kit == null || IsAttached(kit)) {
            return;
        }
        updateCheck.NoteDetachedFocus(DescribeNode(focus.value));
        updateCheck.Remember("focus to the root: the focused node was cut off, " + DescribeKit(kit));
        focus = root.GetNodeID();
        // Only a focus AccessKit doesn't have yet needs sending; the check
        // in NativeUpdate against sentFocus decides that.
        isFocusDirty = false;
    }

    // A kit for the log: its class, and its item's class and name.
    private static String DescribeKit(ItemKit kit) {
        String text = kit.getClass().getSimpleName();
        try {
            Item_ item = kit.GetItem();
            if (item != null) {
                text = text + " for " + item.getClass().getSimpleName() + " \"" + item.GetName() + "\"";
            }
        } catch (RuntimeException error) {
            text = text + " (its item couldn't be read)";
        }
        return text;
    }

    /*
        A node for the log: its kit, whether it hangs from the root, and the
        kits above it. A node with no kit may be a part a control builds
        (GetInternalChildren); finding its owner looks at every kit, which is
        fine as this runs only when an entry is written.
    */
    private String DescribeNode(long value) {
        NodeId id = new NodeId(value);
        ItemKit kit = items.get(id);
        if (kit == null) {
            for (ItemKit owner : items.values()) {
                for (NodeId part : owner.GetInternalChildren()) {
                    if (part.equals(id)) {
                        return "a part built by " + DescribeKit(owner) + " (node " + owner.GetNodeID().value + ")";
                    }
                }
            }
            return "no kit (a removed item, or a part no control builds now)";
        }
        StringBuilder text = new StringBuilder(DescribeKit(kit));
        if (kit != root && !IsAttached(kit)) {
            text.append(", cut off from the root");
        }
        ItemKit above = kit.GetParent();
        int levels = 0;
        while (above != null && levels < 10) {
            text.append(levels == 0 ? "; under " : " < ").append(above.GetNodeID().value)
                .append(' ').append(DescribeKit(above));
            above = above.GetParent();
            levels = levels + 1;
        }
        return text.toString();
    }

    // The focus for the log: Quorum's, the node AccessKit is given, and the last one sent.
    private String DescribeFocus() {
        StringBuilder text = new StringBuilder();
        Item_ keyboard = GetKeyboardFocus();
        text.append("Quorum's focus is ");
        if (keyboard == null) {
            text.append("nothing");
        } else {
            ItemKit kit = GetKit(keyboard);
            text.append(kit == null ? keyboard.getClass().getSimpleName() + " with no kit"
                : kit.GetNodeID().value + " " + DescribeKit(kit));
        }
        text.append("; the focus node is ").append(focus.value)
            .append("; the last focus sent is ").append(sentFocus == null ? "none" : Long.toString(sentFocus.value));
        return text.toString();
    }

    public void  NativeUpdate() {
        RunPendingActions();
        CheckWindowFocus();
        RestoreFocus();
        DropDetachedFocus();
        Check3DItems();
        for (NodeId id : refreshChildren) {
            ItemKit parent = items.get(id);
            if (parent != null) {
                for (ItemKit child : parent.GetChildrenCopy()) {
                    dirtyNodes.add(child.GetNodeID());
                }
            }
        }
        refreshChildren.clear();
        PrepareActivePart();
        final NodeId target = FocusTarget();
        if (!target.equals(sentFocus)) {
            isFocusDirty = true;
        }
        if (needsFullTree || !dirtyNodes.isEmpty() || isFocusDirty) {
            if (!items.containsKey(focus)) {
                // Try again on the next frame.
                return;
            }
            updateSupplied = false;
            adapter.updateIfActive(new TreeUpdateSupplier() {
                @Override
                public TreeUpdate get() {
                    updateSupplied = true;
                    updateCheck.NoteStillRunning();
                    TreeUpdate update;
                    boolean fullTree = needsFullTree;
                    if (needsFullTree) {
                        // The whole tree covers every mark made so far. Marks
                        // made while it is built (a control adding a child as
                        // it is measured) stay for the next update, so a kit
                        // its parent's node missed still reaches AccessKit.
                        dirtyNodes.clear();
                        update = BuildFullTree();
                    } else {
                        update = BuildDirtyNodes();
                    }
                    updateCheck.Check(update, fullTree, describer);
                    return update;
                }
            });
            if (!updateSupplied) {
                // VoiceOver isn't listening: its first look builds the whole tree.
                for (NodeId id : dirtyNodes) {
                    ItemKit kit = items.get(id);
                    if (kit != null) {
                        kit.ClearDirtyInternalChildren();
                    }
                }
                dirtyNodes.clear();
            }
            isFocusDirty = false;
        }
    }

    /*
        An update with the nodes marked dirty. Building a node can mark more:
        a control may add a child while it is measured, which marks the child
        and its parent. The marks are taken before each round of building, so
        the loop never sees the set change under it, and the new marks are
        built in the same update: the new child, and its parent again, so the
        parent's node lists it. A child sent without a parent that lists it
        stops the app (accesskit_consumer: "neither in the current tree nor a
        child of another node"). After MAX_BUILD_ROUNDS, what is left waits
        for the next update.
    */
    private TreeUpdate BuildDirtyNodes() {
        LinkedHashMap<NodeId, Node> built = new LinkedHashMap<NodeId, Node>();
        try {
            int rounds = 0;
            while (!dirtyNodes.isEmpty() && rounds < MAX_BUILD_ROUNDS) {
                ArrayList<NodeId> batch = new ArrayList<NodeId>(dirtyNodes);
                dirtyNodes.clear();
                for (NodeId id : batch) {
                    ItemKit kit = items.get(id);
                    if (kit == null) {
                        continue;
                    }
                    if (!IsAttached(kit)) {
                        WarnDetached(kit);
                        continue;
                    }
                    PutBuilt(built, id, BuildNode(kit));
                    for (NodeId child : kit.GetDirtyInternalChildren()) {
                        PutBuilt(built, child, Identify(child, kit.BuildInternalChild(child)));
                    }
                    kit.ClearDirtyInternalChildren();
                }
                rounds = rounds + 1;
            }
            // Building can move the focus (a control removing the focused
            // item as it is measured), so it is taken again after the build.
            // A focus left under a removed item goes to the root, as in
            // BuildFullTree.
            ItemKit focusedKit = items.get(focus);
            NodeId current = focusedKit != null && IsAttached(focusedKit) ? FocusTarget() : root.GetNodeID();
            TreeUpdate update = TreeUpdate.withFocus(current);
            sentFocus = current;
            for (Map.Entry<NodeId, Node> entry : built.entrySet()) {
                NodeId id = entry.getKey();
                // A node built earlier in this update whose item was removed
                // while a later node was built (a popup moving its menu items
                // as it is measured) must not be sent: no node lists it now,
                // and AccessKit stops the app over it (rule 2). An internal
                // child's id is (kit id << 32) | number, so it stays while
                // the kit that holds it does.
                boolean present = items.containsKey(id)
                    || items.containsKey(new NodeId(id.value >>> 32));
                if (present) {
                    update.add(id, entry.getValue());
                } else {
                    updateCheck.Remember("left out " + id.value
                        + ": removed while this update was built");
                    entry.getValue().drop();
                }
            }
            return update;
        } catch (RuntimeException error) {
            // Nothing of this update reaches AccessKit: send everything next time.
            for (Node node : built.values()) {
                node.drop();
            }
            needsFullTree = true;
            throw error;
        }
    }

    // Keeps the newest node built for an id, freeing one built before it.
    private static void PutBuilt(LinkedHashMap<NodeId, Node> built, NodeId id, Node node) {
        Node old = built.put(id, node);
        if (old != null) {
            old.drop();
        }
    }

    public void  ProgressBarValueChanged(ProgressBarValueChangedEvent_ item) {
        SetItemToDirty(item.GetProgressBar());
    }

    public void  SelectionChanged(SelectionEvent_ event) {
    }

    public void TextSelectionChanged(TextBoxSelection_ selection)
    {
        SetItemToDirty(selection.GetTextBox());
    }

    public void TextSelectionChanged(TextFieldSelection_ selection)
    {
        SetItemToDirty(selection.GetTextField());
    }

    public boolean Select(Item_ item)
    {
        /*
        Not sure what we do in access kit here, but this is when the selection has changed, for example to a tree item.
        I don't think this is directly a focus call, it's a selection call, so this may be different at the access kit level.

        This particular accessibility manager always fires this, regardless of what kind of object it is.
        It may not be enough, but I think even updating it "could" be enough, depending on how selection is implemented.
         */

        // A selection moves VoiceOver's focus only inside the control that
        // has the keyboard focus (or in an open menu). Lists and trees
        // elsewhere also select rows, such as the Team tab restoring its
        // selection when Studio gets the focus back (TeamTab.quorum:1213),
        // and that used to take AccessKit's focus off the focused row.
        if (IsInKeyboardFocus(item)) {
            ChangeFocusNextFrame(item);
        }

        // The kits send each item's selected state; rebuild the item that
        // was selected before and the one selected now.
        if (lastSelected != null && lastSelected != item) {
            SetItemToDirty(lastSelected);
        }
        SetItemToDirty(item);
        lastSelected = item;

        // A list's row count can change without any row it shows being
        // added (rows out of view get no node), so it is sent again as the
        // selection moves (ListKit.SendExtras).
        if (item instanceof ListItem_) {
            SetItemToDirty(((ListItem_) item).GetList());
        }

        return false;
    }

    // The item that has Quorum's keyboard focus, or null.
    private static Item_ GetKeyboardFocus() {
        return GameStateManager.game == null ? null : GameStateManager.game.GetFocus();
    }

    /*
        True if a selected item is where the keyboard is: the focused item
        itself, a row of the focused tree or list, an item inside the
        focused item, or a menu item (an open menu has the keyboard). Also
        true when nothing has the focus.
    */
    private static boolean IsInKeyboardFocus(Item_ item) {
        if (item == null) {
            return false;
        }
        if (item instanceof MenuItem_) {
            return true;
        }
        Item_ focused = GetKeyboardFocus();
        if (focused == null || focused == item) {
            return true;
        }
        if (item instanceof ListItem_ && ((ListItem_) item).GetList() == focused) {
            return true;
        }
        if (item instanceof TreeItem_ && ((TreeItem_) item).GetTree() == focused) {
            return true;
        }
        Item_ above = item.GetAccessibleParent();
        for (int depth = 0; above != null && depth < 64; depth++) {
            if (above == focused) {
                return true;
            }
            above = above.GetAccessibleParent();
        }
        return false;
    }

    /*
        When the focused node leaves the tree, the focus falls back to the
        root (NativeRemove), and nothing else would move it back: Quorum's
        focus didn't change, so no FocusChanged comes. That happens when
        Studio rebuilds the Projects tree after files change on disk, with
        the tree focused. So while the focus is on the root, it goes back to
        Quorum's focus (the selected row of a focused tree or list) as soon
        as that has a node.
    */
    private void RestoreFocus() {
        if (!focus.equals(root.GetNodeID())) {
            return;
        }
        Item_ focused = GetKeyboardFocus();
        if (focused == null) {
            return;
        }
        Item_ selected = GetSelectedItem(focused);
        ChangeFocusNextFrame(selected != null ? selected : focused);
    }

    private void ChangeFocusNextFrame(Item_ item) {
        ItemKit kit = GetKit(item);
        if (kit == null && item != null && NativeAdd(item)) {
            // An item that was hidden when it was added (a list row
            // scrolled out of view, see ListRenderer.RefreshContents) got
            // no kit, and Show doesn't tell accessibility. It is showing
            // now that it is selected or focused, so add it.
            kit = GetKit(item);
        }
        if(kit != null && !kit.GetNodeID().equals(focus)) {
            focus = kit.GetNodeID();
            isFocusDirty = true;
            updateCheck.Remember("focus " + focus.value + ": " + DescribeKit(kit));
        }
    }

    public void  ButtonActivated(Button_ button) {
        // Activating a tab selects it and deselects the others.
        if (button instanceof Tab_) {
            ItemKit kit = GetKit(button);
            if (kit != null) {
                SetChildrenToDirty(kit.GetParent());
            }
        }
    }

    public void  ToggleButtonToggled(ToggleButton_ button) {
        SetItemToDirty(button);
    }

    /*
        A calendar changed: its current day moved, its month changed or a day
        was chosen. Its kit checks whether the days shown changed (which
        gives the days new node ids, CalendarKit.SyncDays), and the grid,
        its rows and days are built again on the next update, with the
        focus on the current day's node while the calendar has the focus.
    */
        /*
        A text box's accessible structure changed (TextBox:NotifyStructureChanged,
        which RichTextBox calls after each layout). The box's tree of ranges
        and runs is built again on the next update (TextboxKit). Nothing is
        announced. startIndex and endIndex say which characters changed;
        TextboxKit builds the whole box again, since an edit can move every
        range after it, so they aren't used yet.
    */
    public void NativeStructureChanged(TextBox_ box, int startIndex, int endIndex) {
        ItemKit kit = GetKit(box);
        if (kit == null) {
            return;
        }
        if (kit instanceof TextboxKit) {
            ((TextboxKit) kit).MarkStructureDirty();
        }
        SetItemToDirty(box);
    }

/*
        A spreadsheet changed: its values, its size, what is on screen, or the
        selection. Its grid, rows and cells are built again on the next
        update (SpreadsheetKit), with the focus on the current cell's node
        while the spreadsheet has the focus.
    */
    public void NativeSpreadsheetChanged(Spreadsheet_ sheet) {
        ItemKit kit = GetKit(sheet);
        if (kit == null) {
            return;
        }
        if (kit instanceof SpreadsheetKit) {
            ((SpreadsheetKit) kit).SyncVisible();
        }
        dirtyNodes.add(kit.GetNodeID());
        isFocusDirty = true;
    }

    public void NativeCalendarChanged(Calendar_ calendar) {
        ItemKit kit = GetKit(calendar);
        if (kit == null) {
            return;
        }
        if (kit instanceof CalendarKit) {
            ((CalendarKit) kit).SyncDays();
        }
        dirtyNodes.add(kit.GetNodeID());
        isFocusDirty = true;
    }

    /*
        A tooltip opened. Showing its dialog added the tooltip's kit (a
        TooltipKit under the root); its control's node now names it as
        describing it. Both are sent on the next update. A control with no
        node, or a tooltip with none, is left alone.
    */
    public void NativeTooltipShown(Tooltip_ tooltip) {
        ClearTooltipOwner();
        ItemKit tooltipKit = GetKit(tooltip);
        if (tooltipKit == null) {
            NativeAdd(tooltip);
            tooltipKit = GetKit(tooltip);
        }
        ItemKit ownerKit = GetKit(tooltip.GetOwner());
        if (tooltipKit == null || ownerKit == null) {
            return;
        }
        ownerKit.SetDescribedBy(tooltipKit.GetNodeID());
        tooltipOwner = ownerKit;
        dirtyNodes.add(ownerKit.GetNodeID());
        dirtyNodes.add(tooltipKit.GetNodeID());
    }

    /*
        A tooltip is closing: its control's node stops naming it, in the same
        update that removes the tooltip's node.
    */
    public void NativeTooltipHidden(Tooltip_ tooltip) {
        ClearTooltipOwner();
    }

    // Takes the described-by relation off the tooltip's control, if any.
    private void ClearTooltipOwner() {
        if (tooltipOwner == null) {
            return;
        }
        tooltipOwner.SetDescribedBy(null);
        NodeId id = tooltipOwner.GetNodeID();
        if (items.containsKey(id)) {
            dirtyNodes.add(id);
        }
        tooltipOwner = null;
    }

    /*
        A tree or list that gains focus has already reported its selection
        (Tree.GainedFocus forces a selection event), and this runs later in
        the same frame (Accessibility.Update). Focusing the container would
        undo that, leaving VoiceOver on the whole tree, so the selected item
        keeps the focus.
    */
    public void  FocusChanged(FocusEvent_ event) {
        Item_ item = event.GetNewFocus();
        if(item != null) {
            Item_ selected = GetSelectedItem(item);
            ChangeFocusNextFrame(selected != null ? selected : item);
        }
    }

    // The selected item of a tree or list, or null.
    private static Item_ GetSelectedItem(Item_ item) {
        if (item instanceof Tree_) {
            TreeSelection_ selection = ((Tree_) item).GetSelection();
            if (selection != null && !selection.IsEmpty()) {
                return selection.GetTreeItem();
            }
        } else if (item instanceof List_) {
            ListSelection_ selection = ((List_) item).GetSelection();
            if (selection != null && !selection.IsEmpty()) {
                return selection.GetListItem();
            }
        }
        return null;
    }

    /*
        A row of a List. The list's renderer hides the rows that are out of
        view only to skip drawing them, and Show doesn't tell accessibility,
        so hidden rows get a node too: VoiceOver counts a list's rows by its
        children, so a row without a node is missing from "x of y".
    */
    private static boolean IsListRow(Item_ item) {
        return item instanceof ListItem_ && ((ListItem_) item).GetList() != null;
    }

    // A List drawn as a tree (List:SetTreeAccessibility).
    private static boolean IsTreeList(Item_ item) {
        return item instanceof List_ && ((List_) item).HasTreeAccessibility();
    }

    /*
        The row a tree-like list draws this row under: the nearest row above
        it with a smaller level (ListItem:GetAccessibilityLevel), or null for
        a top row. Its kit goes under that row's kit, so VoiceOver finds its
        siblings as Tree items' (the Projects tree reads "2 of 5" that way).
    */
    private static Item_ GetParentRow(ListItem_ row) {
        List_ list = row.GetList();
        if (list == null || !list.HasTreeAccessibility()) {
            return null;
        }
        int level = row.GetAccessibilityLevel();
        if (level <= 0) {
            return null;
        }
        int index = list.GetIndexOf(row);
        for (int i = index - 1; i >= 0; i--) {
            ListItem_ other = list.GetListItem(i);
            if (other.GetAccessibilityLevel() < level) {
                return other;
            }
        }
        return null;
    }

    private ItemKit GetKitFromCode(Item_ item) {
        int code = item.GetAccessibilityCode();
        ItemKit itemKit = null;
        if (code == item.Get_Libraries_Interface_Item__NOT_ACCESSIBLE_() || (!item.IsShowing() && !IsListRow(item))) {
            return null;
        } else if (code == item.Get_Libraries_Interface_Item__ITEM_()) {
            itemKit = item instanceof Item3D_ ? new Item3DKit() : new ItemKit();
        } else if (code == item.Get_Libraries_Interface_Item__CUSTOM_()) {
            itemKit = item instanceof Item3D_ ? new Item3DKit() : new ItemKit();
        } else if (code == item.Get_Libraries_Interface_Item__CHECKBOX_()) {
            CheckboxKit kit = new CheckboxKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__RADIO_BUTTON_()) {
            RadioButtonKit kit = new RadioButtonKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__BUTTON_()) {
            ButtonKit kit = new ButtonKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__TOGGLE_BUTTON_()) {
            ToggleButtonKit kit = new ToggleButtonKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__TEXTBOX_()) {
            TextboxKit kit = new TextboxKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__MENU_BAR_()) {
            MenuBarKit kit = new MenuBarKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__MENU_ITEM_()) {
            MenuItemKit kit = new MenuItemKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__PANE_()) {
            PaneKit kit = new PaneKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__TREE_()) {
            TreeKit kit = new TreeKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__TREE_ITEM_()) {
            TreeItemKit kit = new TreeItemKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__TOOLBAR_()) {
            ToolbarKit kit = new ToolbarKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__TAB_()) {
            TabKit kit = new TabKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__TAB_PANE_()) {
            TabPaneKit kit = new TabPaneKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__TABLE_()) {
            if (item instanceof Spreadsheet_) {
                SpreadsheetKit kit = new SpreadsheetKit();
                itemKit = kit;
            } else {
                TableKit kit = new TableKit();
                itemKit = kit;
            }
        } else if (code == item.Get_Libraries_Interface_Item__TEXT_FIELD_()) {
            TextFieldKit kit = new TextFieldKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__LIST_()) {
            ListKit kit = new ListKit(IsTreeList(item));
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__LIST_ITEM_()) {
            ListItemKit kit = new ListItemKit(item instanceof ListItem_ && IsTreeList(((ListItem_) item).GetList()));
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__TREE_TABLE_()) {
            TreeTableKit kit = new TreeTableKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__DIALOG_()) {
            DialogKit kit = new DialogKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__POPUP_MENU_()) {
            PopupMenuKit kit = new PopupMenuKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__PROGRESS_BAR_()) {
            ProgressBarKit kit = new ProgressBarKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__TREE_TABLE_CELL_()) {
            TreeTableCellKit kit = new TreeTableCellKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__GROUP_()) {
            GroupKit kit = new GroupKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__CHART_()) {
            ChartKit kit = new ChartKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__CHART_SECTION_()) {
            ChartSectionKit kit = new ChartSectionKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__CHART_ITEM_()) {
            ChartItemKit kit = new ChartItemKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__LABEL_()) {
            LabelKit kit = new LabelKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__SLIDER_()) {
            SliderKit kit = new SliderKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__COMBO_BOX_()) {
            ComboBoxKit kit = new ComboBoxKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__COLOR_WELL_()) {
            ColorWellKit kit = new ColorWellKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__CALENDAR_()) {
            CalendarKit kit = new CalendarKit();
            itemKit = kit;
        } else if (code == item.Get_Libraries_Interface_Item__TOOLTIP_()) {
            // A tooltip of plain text has no node: as with AppKit's own
            // tooltips, its words are its control's help (ItemKit). One with
            // content, such as buttons, is a node, so VoiceOver can reach them.
            if (item instanceof Tooltip_ && ((Tooltip_) item).GetContent() == null) {
                return null;
            }
            TooltipKit kit = new TooltipKit();
            itemKit = kit;
        }
        return itemKit;
    }
    public boolean NativeAdd(Item_ item)
    {
        //first has this item already been added
        ItemKit existingKit = GetKit(item);
        if(existingKit != null) {
            return true;
        }

        //second, before we possibly recurse into the parent, see if the
        //item even has an accessible representation
        ItemKit itemKit = GetKitFromCode(item);
        if (itemKit == null) {
            return false;
        }

        //third, if it's been added, accesskit seems to require parent hierarchies, at least in this design
        //be ordered parent to child. That might be dangerous quorum side, because that's definitely a contract
        //someone could violate, but we'll give it a try for the end of the hackathon.
        //as such, try the parent next
        Item_ parent = GetParentForKit(item);
        ItemKit parentKit;
        if (parent != null) {
            parentKit = GetKit(parent);

            if(parentKit == null) { //the parent isn't actually a node, it needs to be added to the hierarchy
                NativeAdd(parent);
                parentKit = GetKit(parent); //null if the parent has no kit.
                //if the parent kit is still null, just add it to the root
                if(parentKit == null) {
                    parentKit = root;
                }
            }
        } else {
            parentKit = root;
        }

        itemKit.SetItem(item);
        NodeId id = itemKit.GetNodeID();
        items.put(id, itemKit);
        kitsByItem.put(item, itemKit);
        if (itemKit instanceof Item3DKit) {
            kits3D.add((Item3DKit) itemKit);
        }
        dirtyNodes.add(id);
        parentKit.AddChild(itemKit);
        dirtyNodes.add(parentKit.GetNodeID());
        updateCheck.Remember("added " + id.value + ": " + DescribeKit(itemKit)
            + ", under " + parentKit.GetNodeID().value);
        return true;
    }

    /*
        The item whose kit holds this one: the accessible parent, except
        that a submenu's items go under their menu item (MenuItemKit puts
        them in a menu), not straight under the menu bar, where
        GetAccessibleParent puts them (a MenuItem isn't an accessible
        parent, so its panel's items skip it).
    */
    private Item_ GetParentForKit(Item_ item) {
        if (item instanceof ListItem_) {
            Item_ row = GetParentRow((ListItem_) item);
            if (row != null) {
                return row;
            }
        }
        if (item instanceof MenuItem_) {
            MenuItem_ menu = ((MenuItem_) item).GetParentMenu();
            if (menu != null && GetKit(menu) != null) {
                return menu;
            }
        }
        return item.GetAccessibleParent();
    }

    public boolean NativeRemove(Item_ item)
    {
        ItemKit kit = GetKit(item);
        if(kit != null) {
            NodeId id = kit.GetNodeID();
            updateCheck.Remember("removed " + id.value + ": " + DescribeKit(kit)
                + (kit.GetChildrenCopy().isEmpty() ? "" : ", with kits under it"));
            items.remove(id);
            kitsByItem.remove(item);
            MacAccessibilityExtras.remove(id);
            if (kit instanceof MenuItemKit) {
                MacAccessibilityExtras.remove(((MenuItemKit) kit).GetMenuID());
            }
            if (kit instanceof TextboxKit) {
                ((TextboxKit) kit).ForgetHeadings();
            }
            // A node may only name nodes in the tree: a control stops naming
            // its tooltip when either goes away.
            if (kit == tooltipOwner || (tooltipOwner != null && id.equals(tooltipOwner.GetDescribedBy()))) {
                ClearTooltipOwner();
            }
            ItemKit parent = kit.GetParent();
            NodeId parentID = parent.GetNodeID();
            if (items.containsKey(parentID)) {
                dirtyNodes.add(parentID);
            }
            dirtyNodes.remove(id);
            if (kit instanceof Item3DKit) {
                kits3D.remove(kit);
            }
            kit.RemoveFromParent();
            // Rows a tree-like list drew under this row (GetParentForKit) are
            // its kit's children but not its Quorum children; take them out
            // too, so none is left under a node that is gone. They come back
            // when shown or selected.
            if (kit instanceof ListItemKit) {
                for (ItemKit child : kit.GetChildrenCopy()) {
                    NativeRemove(child.GetItem());
                }
            }
            if (id.equals(focus)) {
                // AccessKit needs a focus that is in the tree, and
                // NativeUpdate sends nothing while the focus is missing.
                // RestoreFocus moves it back once Quorum's focus has a node.
                focus = root.GetNodeID();
                isFocusDirty = true;
                updateCheck.Remember("focus to the root: the focused item was removed");
            }
            if (item == lastSelected) {
                lastSelected = null;
            }
        }
        return false;
    }

    /*
        A menu opened or closed: its menu (MenuItemKit) appears or goes, and
        VoiceOver is told, as a native menu tells it (AXMenuOpened,
        AXMenuClosed), after the update that adds or removes the menu.
    */
    public void  MenuChanged(MenuChangeEvent_ event) {
        MenuItem_ item = event.GetMenuItem();
        SetItemToDirty(item);
        ItemKit kit = GetKit(item);
        if (kit instanceof MenuItemKit) {
            NodeId menu = ((MenuItemKit) kit).GetMenuID();
            int type = event.GetEventType();
            if (type == event.Get_Libraries_Interface_Events_MenuChangeEvent__OPENED_()) {
                MacAccessibilityExtras.queueNotice(menu, kit.GetNodeID(), MacAccessibilityExtras.MENU_OPENED);
            } else if (type == event.Get_Libraries_Interface_Events_MenuChangeEvent__CLOSED_()) {
                MacAccessibilityExtras.queueNotice(menu, kit.GetNodeID(), MacAccessibilityExtras.MENU_CLOSED);
            }
        }
    }

    /*
        A tree item opened or closed (a PropertiesSectionItem too). Its
        items arrive or leave through NativeAdd and NativeRemove; the item
        is rebuilt for its expanded state, and VoiceOver is told, as
        NSOutlineView tells it (AXRowExpanded or AXRowCollapsed on the row,
        AXRowCountChanged on the outline).
    */
    public void  TreeChanged(TreeChangeEvent_ event) {
        SetItemToDirty(event.GetTree());
        TreeItem_ item = event.GetTreeItem();
        SetItemToDirty(item);
        ItemKit itemKit = GetKit(item);
        if (itemKit != null) {
            int type = event.GetEventType();
            if (type == event.Get_Libraries_Interface_Events_TreeChangeEvent__OPENED_()) {
                MacAccessibilityExtras.queueNotice(itemKit.GetNodeID(), null, MacAccessibilityExtras.ROW_EXPANDED);
            } else if (type == event.Get_Libraries_Interface_Events_TreeChangeEvent__CLOSED_()) {
                MacAccessibilityExtras.queueNotice(itemKit.GetNodeID(), null, MacAccessibilityExtras.ROW_COLLAPSED);
            }
        }
        ItemKit treeKit = GetKit(event.GetTree());
        if (treeKit != null) {
            MacAccessibilityExtras.queueNotice(treeKit.GetNodeID(), null, MacAccessibilityExtras.ROW_COUNT_CHANGED);
        }
    }

    public void  TreeTableChanged(TreeTableChangeEvent_ event) {
//        SetItemToDirty(event.GetTreeTable());
    }

    public void  ControlActivated(ControlActivationEvent_ event) {
        /*
        I don't know what this one does exactly and the documentation Quorum side is vague. UIA doesn't
        have an implementation for it, so it may not do anything. I'm leaving it blank for now.
         */
    }

    public void  TextChanged(TextChangeEvent_ event) {
        Control_ control = event.GetControl();
        SetItemToDirty(control);
        ItemKit kit = GetKit(control);
        if(kit == null) {
            return;
        }
        if (kit instanceof TextFieldKit) {
            TextFieldKit fieldKit = (TextFieldKit)kit;
            fieldKit.SetTextDirty();
        } else if(kit instanceof TextboxKit && control instanceof TextBox_) {
            TextboxKit boxKit = (TextboxKit)kit;
            int type = event.GetEventType();
            int index = event.GetIndex();
            TextBox_ box = (TextBox_) control;
            int line = box.GetLineIndexOfCharacter(index); //the line number of the index.
            final int ADDED = event.Get_Libraries_Interface_Events_TextChangeEvent__ADDED_();
            final int DELETED = event.Get_Libraries_Interface_Events_TextChangeEvent__DELETED_();
            final int MODIFIED = event.Get_Libraries_Interface_Events_TextChangeEvent__MODIFIED_();
            if(type == ADDED) { //text added
                String input = event.GetAddedText();
                boolean isMultiLine = IsMultiline(input);
                if(!isMultiLine) { //just update the line
                    boxKit.MarkLineDirty(line);
                } else { //invalidate the line and any line after it.
                    boxKit.MarkLinesDirty(line);
                }
            } else  if(type == DELETED) {
                String input = event.GetDeletedText();
                boolean isMultiLine = IsMultiline(input);
                if(!isMultiLine) { //just update the line
                    boxKit.MarkLineDirty(line);
                } else { //invalidate the line and any line after it.
                    boxKit.MarkLinesDirty(line);
                }
            /*
            If the text is modified, it means that the content at the cursor was deleted and this is
            get deleted text. The content it was replaced with it get added text. If either one is multi-line
            we will need to refresh the lines after it.
             */
            } else if (type == MODIFIED) {
                String textDeletedAtCaret = event.GetDeletedText();
                String textReplacedAtCaret = event.GetAddedText();
                boolean isMultiLine = IsMultiline(textDeletedAtCaret) || IsMultiline(textReplacedAtCaret);
                if(!isMultiLine) { //just update the line
                    boxKit.MarkLineDirty(line);
                } else { //invalidate the line and any line after it.
                    boxKit.MarkLinesDirty(line);
                }
            }

        }
    }

    public boolean IsMultiline(String input) {
        if(input == null) {
            return false;
        } else {
            return input.contains("\n") || input.contains("\r\n") || input.contains("\r");
        }
    }

    public void  WindowFocusChanged(WindowFocusEvent_ event) {
        if (event != null) {
            SetWindowFocus(event.IsFocused());
        }
    }

    /*
        Asks VoiceOver to say value, without moving focus: the text goes
        into a live region (AnnouncerKit). The two announcers take turns,
        and the other one is emptied, so a repeated message is spoken again.
    */
    public void  Notify(Item_ item, String value) {
        Announce(value, Live.ASSERTIVE);
    }

    /*
        notificationType is one of AccessibilityManager's constants. An aborted
        action interrupts VoiceOver; anything else waits for it to finish
        speaking.
    */
    public void  Notify(Item_ item, String value, int notificationType) {
        final int ACTION_ABORTED_NOTIFICATION = 1;  // AccessibilityManager.quorum
        Announce(value, notificationType == ACTION_ABORTED_NOTIFICATION ? Live.ASSERTIVE : Live.POLITE);
    }

    private void Announce(String value, Live live) {
        if (value == null || value.isEmpty()) {
            return;
        }
        AnnouncerKit now = announcers[currentAnnouncer];
        AnnouncerKit other = announcers[1 - currentAnnouncer];
        now.SetText(value, live);
        other.SetText(null, live);
        dirtyNodes.add(now.GetNodeID());
        dirtyNodes.add(other.GetNodeID());
        currentAnnouncer = 1 - currentAnnouncer;
    }

    public void  Shutdown() {
        try { //I think this is ok. Just shut down.
            adapter.close();
        } catch(Exception e) {
        }
    }

    public static int GetCellRowIndex(Object_ object)
    {
        // A spreadsheet's cells aren't items (SpreadsheetKit makes their nodes).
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
    or Spreadsheet. If a Cell or TreeTableCell is given, gives information about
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
}
