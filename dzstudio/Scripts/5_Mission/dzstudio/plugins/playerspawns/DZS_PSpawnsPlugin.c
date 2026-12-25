// The Player spawns layer: the player spawn points of the base (cfgplayerspawnpoints.xml of vanilla or the mission
// folder chosen for the project) with the project's changes. A point is shown as a survivor standing there
// (DZS_PSpawnFigures), in every layer as scenery and editable only in this one. Hover frames a figure and names its
// group, the selection gets frame, ring and label; a figure is dragged to move its point. The right list groups the
// points by section and group (a group selected marks all its points, with arrows at the screen edge to those out of
// view), Alt held or the switch "Markers" shows every point as a dot, and the map (M) shows all points. The left list
// offers the groups (a new point for one) and a new group per section; placed by a click in the scene or by dragging.
class DZS_PSpawnsActions : DZS_ActionHandler
{
	DZS_PSpawnsPlugin m_P;

	override bool IsActionChecked(string actionId)
	{
		if (actionId == "pspawns.layer")
			return m_P.m_On;
		if (actionId == "pspawns.markers")
			return m_P.MarkersSwitch();
		if (actionId == "pspawns.figures")
			return m_P.FiguresEverywhere();
		return false;
	}

	override bool IsActionEnabled(string actionId, out string reasonDe, out string reasonEn)
	{
		if (!m_P.Kernel().GetShown())
		{
			reasonDe = "Kein Projekt offen";
			reasonEn = "No project open";
			return false;
		}
		return true;
	}

	override void OnAction(string actionId)
	{
		if (actionId == "pspawns.layer")
			m_P.SetOn(true);
		else if (actionId == "pspawns.markers")
			m_P.FlipSetting("pspawns.markers", m_P.MarkersSwitch());
		else if (actionId == "pspawns.figures")
			m_P.FlipSetting("pspawns.figures", m_P.FiguresEverywhere());
	}
}

// While the layer is on, delete removes the selected point instead of objects.
class DZS_PSpawnsOverride : DZS_ActionOverride
{
	DZS_PSpawnsPlugin m_P;

	override bool Claims(string actionId)
	{
		return actionId == "placement.delete" || actionId == "placement.duplicate" || actionId == "placement.selectAll";
	}

	override bool IsActionEnabled(string actionId, out string reasonDe, out string reasonEn)
	{
		if (actionId == "placement.delete")
			return m_P.m_Sel != "" || m_P.m_SelGroup != "";
		return false;
	}

	override void OnAction(string actionId)
	{
		if (actionId != "placement.delete")
			return;
		if (m_P.m_Sel != "")
			m_P.RemoveSelected();
		else
			m_P.RemoveGroup(m_P.m_SelGroup);
	}
}

class DZS_PSpawnsEsc : DZS_EscHandler
{
	DZS_PSpawnsPlugin m_P;

	override bool IsEscActive()
	{
		return m_P.m_On;
	}

	override void OnEsc()
	{
		if (m_P.m_PlaceKey != "")
			m_P.Arm("", false);
		else if (m_P.m_Sel != "")
			m_P.Select("");
		else if (m_P.m_SelGroup != "")
			m_P.SelectGroup("");
		else
			m_P.SetOn(false);
	}
}

class DZS_PSpawnsLayer : DZS_Layer
{
	DZS_PSpawnsPlugin m_P;

	override string Id() { return DZS_PSpawnsPlugin.LAYER; }
	override bool IsOn() { return m_P.m_On; }
	override void TurnOff() { m_P.SetOn(false); }
	override string CatalogTitle() { return DZS_Texts.Pick("Spawn-Gruppen", "Spawn groups"); }
	override int ExtraRev() { return m_P.PointsGen(); }

	// A new group per section, then each group of base and project: a new spawn point for it.
	override void Extra(array<ref DZS_LayerEntry> into)
	{
		array<string> secs = DZS_PSpawnsBase.Sections();
		foreach (string sec : secs)
		{
			DZS_LayerEntry ne = new DZS_LayerEntry();
			ne.m_Key = "new:" + sec;
			string nt = DZS_Texts.Pick("Neue Gruppe · ", "New group · ");
			ne.m_Name = nt + DZS_PSpawnsBase.SectionTitle(sec);
			ne.m_Sub = DZS_Texts.Pick("Gruppe mit einem ersten Punkt", "Group with a first point");
			ne.m_Icon = "plus";
			into.Insert(ne);
		}
		array<string> keys = m_P.GroupKeys();
		foreach (string gk : keys)
		{
			DZS_PSpawnGroup g = m_P.GroupOf(gk);
			if (!g || g.m_Kept)
				continue;
			DZS_LayerEntry le = new DZS_LayerEntry();
			le.m_Key = "g:" + gk;
			le.m_Name = DZS_PSpawnsBase.GroupTitle(g.m_Section, g.m_Name);
			string pts = DZS_PSpawnsPlugin.PointsText(m_P.PointsOf(gk));
			string sub = DZS_Texts.Pick("Neuer Spawnpunkt · ", "New spawn point · ");
			le.m_Sub = sub + pts;
			le.m_Icon = "users";
			into.Insert(le);
		}
	}
	override void Arm(string key, bool drag) { m_P.Arm(key, drag); }
	override string Armed() { return m_P.m_PlaceKey; }
	override string MiniMapSig() { return DZS_MapMarks.Stamp().ToString(); }
	override void MiniMapMarks(array<ref DZS_MapMark> into) { DZS_MapMarks.Of(DZS_PSpawnsPlugin.LAYER, into); }
}

// The right list: one header row per group ("h:<section>:<group>", sorted, with its count), the points of an open
// group below it. A header click selects the group (and opens it, or closes it when it was selected already).
class DZS_PSpawnsList : DZS_LayerListSource
{
	DZS_PSpawnsPlugin m_P;
	protected ref array<DZS_PSpawnPoint> m_Rows = new array<DZS_PSpawnPoint>();
	protected ref array<string> m_Heads = new array<string>();
	protected ref map<string, int> m_Counts = new map<string, int>();
	protected int m_RowsGen = -1;

	protected void Sync()
	{
		if (m_RowsGen == m_P.m_Gen)
			return;
		m_RowsGen = m_P.m_Gen;
		m_Rows.Clear();
		m_Heads.Clear();
		m_Counts.Clear();
		map<string, ref array<DZS_PSpawnPoint>> by = new map<string, ref array<DZS_PSpawnPoint>>();
		foreach (DZS_PSpawnPoint p : m_P.m_Points)
		{
			if (p.m_Gone)
				continue;
			array<DZS_PSpawnPoint> list = by.Get(p.GroupKey());
			if (!list)
			{
				list = new array<DZS_PSpawnPoint>();
				by.Set(p.GroupKey(), list);
			}
			list.Insert(p);
		}
		array<string> keys = m_P.GroupKeys();
		foreach (string gk : keys)
		{
			array<DZS_PSpawnPoint> pts = by.Get(gk);
			int n = 0;
			if (pts)
				n = pts.Count();
			m_Rows.Insert(null);
			m_Heads.Insert(gk);
			m_Counts.Set(gk, n);
			if (!pts || !m_P.IsOpen(gk))
				continue;
			foreach (DZS_PSpawnPoint q : pts)
			{
				m_Rows.Insert(q);
				m_Heads.Insert(gk);
			}
		}
	}

	override int Gen() { return m_P.m_Gen; }
	override int RowCount() { Sync(); return m_Rows.Count(); }
	override bool RowHeader(int i) { return m_Rows[i] == null; }
	override bool RowOpen(int i) { return m_P.IsOpen(m_Heads[i]); }

	override string RowKey(int i)
	{
		if (!m_Rows[i])
			return "h:" + m_Heads[i];
		return m_Rows[i].Key();
	}

	override string RowTitle(int i)
	{
		if (!m_Rows[i])
		{
			DZS_PSpawnGroup g = m_P.GroupOf(m_Heads[i]);
			if (!g)
				return m_Heads[i];
			return DZS_PSpawnsBase.GroupTitle(g.m_Section, g.m_Name);
		}
		return "x " + Math.Round(m_Rows[i].m_X) + " · z " + Math.Round(m_Rows[i].m_Z);
	}

	override string RowSub(int i)
	{
		DZS_PSpawnPoint p = m_Rows[i];
		if (!p)
			return m_Counts.Get(m_Heads[i]).ToString();
		string s = "";
		if (p.m_Kept)
			s = DZS_Texts.Pick("außerhalb angelegt", "made outside");
		else if (p.m_Own)
			s = DZS_Texts.Pick("eigener Punkt", "own point");
		else if (p.m_Moved)
			s = DZS_Texts.Pick("verschoben", "moved");
		int others = m_P.StackSize(p) - 1;
		if (others > 0)
		{
			string here = m_P.HereText(others + 1);
			if (s != "")
				s += " · ";
			s += here;
		}
		return s;
	}

	override int RowColor(int i)
	{
		if (!m_Rows[i])
			return DZS_Color.Get("textMuted");
		return m_P.ColorOf(m_Rows[i]);
	}

	override string SelectedKey()
	{
		if (m_P.m_Sel != "")
			return m_P.m_Sel;
		if (m_P.m_SelGroup != "")
			return "h:" + m_P.m_SelGroup;
		return "";
	}

	override void SelectRow(string key)
	{
		if (key.IndexOf("h:") == 0)
		{
			string gk = key.Substring(2, key.Length() - 2);
			if (m_P.m_SelGroup == gk)
				m_P.SetOpen(gk, !m_P.IsOpen(gk));
			else
				m_P.SetOpen(gk, true);
			m_P.SelectGroup(gk);
			return;
		}
		m_P.Select(key);
	}

	override void FocusRow(string key)
	{
		if (key.IndexOf("h:") == 0)
		{
			DZS_PSpawnPoint n = m_P.NearestOf(key.Substring(2, key.Length() - 2));
			if (n)
				DZS_LayerRay.Focus(n.m_X, n.m_Z, 8);
			return;
		}
		DZS_PSpawnPoint p = m_P.PointOf(key);
		if (p)
			DZS_LayerRay.Focus(p.m_X, p.m_Z, 8);
	}

	override void HoverRow(string key)
	{
		if (key.IndexOf("h:") == 0)
			key = "";
		m_P.m_ListHover = key;
	}

	override string EmptyText()
	{
		if (m_P.Loading())
			return DZS_Texts.Pick("Spawnpunkte werden gelesen …", "Reading spawn points …");
		if (!m_P.HasBase())
			return DZS_Texts.Pick("Keine Basis geladen", "No base loaded");
		return DZS_Texts.Pick("Keine Spawnpunkte", "No spawn points");
	}
}

// Double click on a player spawn point of the map: into the layer, the point selected, the camera there.
class DZS_PSpawnsMapOwner : DZS_MapMarkOwner
{
	DZS_PSpawnsPlugin m_P;

	override void OnMapMarkAction(string markId)
	{
		m_P.GoTo(markId, true);
	}
}

[DZS_RegisterPlugin(DZS_PSpawnsPlugin)]
class DZS_PSpawnsPlugin : DZS_Plugin
{
	static const string LAYER = "pspawns";
	static const string TOOL = "pspawns";
	static const string PANEL = "pspawns.group";
	static const string LIST = "pspawns.list";
	static const float LOAD_MS = 4;
	static const float PLAN_EVERY = 0.5;
	static const int ARROWS = 5;

	bool m_On;
	string m_Sel;
	// a group chosen in the list ("<section>:<name>"): all its points marked
	string m_SelGroup;
	string m_Hover;
	// the point row under the pointer in the right list
	string m_ListHover;
	// from the left list: "g:<section>:<group>" (a new point of the group) or "new:<section>" (a new group); placed by
	// the next click, or where a drag from the list is let go
	string m_PlaceKey;
	protected bool m_PlaceDrag;
	int m_Gen;
	// bumped when the points change (stacks, figures and map marks follow)
	protected int m_PtsGen;
	protected bool m_World;
	protected ref DZS_PSpawnsActions m_Actions;
	protected ref DZS_PSpawnsOverride m_Override;
	protected ref DZS_PSpawnsEsc m_Esc;
	protected ref DZS_PSpawnsLayer m_Layer;
	protected ref DZS_PSpawnsPanel m_Panel;
	protected ref DZS_PSpawnsList m_ListSrc;
	protected ref DZS_PSpawnsMapOwner m_MapOwner;
	protected ref DZS_PSpawnsBase m_Base;
	protected string m_BaseFor;
	protected ref DZS_PSpawnsLoad m_Load;
	ref array<ref DZS_PSpawnGroup> m_Groups = new array<ref DZS_PSpawnGroup>();
	ref array<ref DZS_PSpawnPoint> m_Points = new array<ref DZS_PSpawnPoint>();
	protected ref map<string, DZS_PSpawnGroup> m_GroupByKey = new map<string, DZS_PSpawnGroup>();
	protected ref array<string> m_GroupKeys = new array<string>();
	protected int m_ViewVer = -1;
	protected int m_StateVer;
	protected CanvasWidget m_Canvas;
	protected ref DZS_PointerHint m_HoverHint;
	protected ref DZS_PointerHint m_SelPlate;
	protected ref DZS_PSpawnFigures m_Figures = new DZS_PSpawnFigures();
	// points on the same spot (rounded to the metre): one figure stands for all
	protected ref map<string, ref array<DZS_PSpawnPoint>> m_Stacks = new map<string, ref array<DZS_PSpawnPoint>>();
	protected ref array<string> m_StackOrder = new array<string>();
	protected ref map<string, string> m_StackOf = new map<string, string>();
	protected ref map<string, DZS_PSpawnPoint> m_ByKey = new map<string, DZS_PSpawnPoint>();
	protected int m_StacksGen = -1;
	protected ref map<string, bool> m_Open = new map<string, bool>();
	protected float m_PlanWait;
	protected int m_PlanGen = -1;
	protected bool m_PlanOn;
	protected int m_MarksGen = -1;
	protected string m_MarksSel;
	protected string m_MarksGroup;
	protected bool m_LmbWas;
	protected bool m_Drag;
	protected float m_PressX;
	protected float m_PressY;
	protected bool m_Press;
	// a click on the selected figure of a stack steps to the stack's next point when it ends without a drag
	protected bool m_Cycle;
	protected float m_ClickAt = -10;
	protected string m_ClickStack;
	protected DZS_PSpawnPoint m_SelP;
	protected DZS_PSpawnPoint m_HoverP;
	protected DZS_PSpawnPoint m_ListP;

	override string GetName() { return LAYER; }

	DZS_Kernel Kernel() { return m_Kernel; }

	int PointsGen() { return m_PtsGen; }

	// Whether a group of that name is in the section, removed base groups included.
	protected bool NameTaken(string section, string name)
	{
		foreach (DZS_PSpawnGroup g : m_Groups)
		{
			if (g.m_Section == section && g.m_Name == name)
				return true;
		}
		return false;
	}

	protected void WarmFigures()
	{
		if (FiguresEverywhere())
			DZS_PSpawnFigures.Warm();
	}

	override void OnRegister()
	{
		DZS_TypeRegistry types = m_Kernel.GetTypes();
		types.RegisterOperationType(LAYER, DZS_PSpawnsModel.OP, 1);
		array<string> parents = {DZS_KIND_PROJECT};
		types.RegisterElementKind(LAYER, DZS_PSpawnsModel.GROUP, 1, parents);
		types.RegisterElementKind(LAYER, DZS_PSpawnsModel.POINT, 1, parents);
		types.RegisterElementKind(LAYER, DZS_PSpawnsModel.GONE, 1, parents);
		DZS_PSpawnsSection section = new DZS_PSpawnsSection();
		DZS_ProjectSections.Add(section);
		DZS_Settings st = m_Kernel.GetSettings();
		st.Define("pspawns.markers", DZS_Json.Boolean(false));
		st.Define("pspawns.figures", DZS_Json.Boolean(true));
		DZS_MapStart.Leaving().Insert(WarmFigures);
		m_Actions = new DZS_PSpawnsActions();
		m_Actions.m_P = this;
		m_Override = new DZS_PSpawnsOverride();
		m_Override.m_P = this;
		m_Layer = new DZS_PSpawnsLayer();
		m_Layer.m_P = this;
		DZS_Layers.Add(m_Layer);
		m_MapOwner = new DZS_PSpawnsMapOwner();
		m_MapOwner.m_P = this;
		DZS_UiRegistry ui = m_Kernel.GetUi();
		DZS_LayersPlugin.Register(ui, LAYER, "pspawns.layer", LAYER, "Spieler-Spawns", "Player spawns", "users", "5", 25, m_Actions);
		ui.RegisterAction(LAYER, "pspawns.tool.select", "Auswählen und verschieben", "Select and move", null, m_Actions);
		ui.SetListed("pspawns.tool.select", false);
		ui.RegisterTool(LAYER, "pspawns.tool.select", "Auswählen und verschieben", "Select and move", "tools", "mouse-pointer-2", 10);
		ui.SetToolLayer("pspawns.tool.select", LAYER);
		ui.SetToolTip("pspawns.tool.select", "Auswählen und verschieben — Figur anklicken, ziehen", "Select and move — click a figure, drag it", "");
		ui.SetActionLayer("pspawns.tool.select", LAYER);
		ui.RegisterAction(LAYER, "pspawns.markers", "Markierungen", "Markers", null, m_Actions);
		ui.RegisterTool(LAYER, "pspawns.markers", "Markierungen", "Markers", "switches", "eye", 20);
		ui.SetToolLabelled("pspawns.markers");
		ui.SetToolLayer("pspawns.markers", LAYER);
		ui.SetToolTip("pspawns.markers", "Markierungen — jeden Spawnpunkt als Punkt zeigen (Alt halten: nur solange gedrückt)", "Markers — show every spawn point as a dot (hold Alt: only while held)", "");
		ui.SetActionLayer("pspawns.markers", LAYER);
		ui.RegisterAction(LAYER, "pspawns.figures", "Spieler-Spawns in allen Ebenen", "Player spawns in every layer", null, m_Actions);
		ui.AddMenuEntry("view", "pspawns.figures", 345, true);
		m_ListSrc = new DZS_PSpawnsList();
		m_ListSrc.m_P = this;
		ui.RegisterPanel(LAYER, LIST, "Spieler-Spawnpunkte", "Player spawn points", "right", "users", new DZS_LayerList(m_ListSrc), 14);
		ui.SetPanelShown(LIST, false);
		m_Panel = new DZS_PSpawnsPanel(this);
		ui.RegisterPanel(LAYER, PANEL, "Gruppe", "Group", "right", "users", m_Panel, 15);
		ui.SetPanelShown(PANEL, false);
	}

	override void OnSessionStart(string world)
	{
		m_World = world != "";
		if (!m_World)
			return;
		Widget layer = m_Kernel.GetScreen().GetSceneLayer();
		m_Canvas = CanvasWidget.Cast(DZS_W.Make("dzstudio/gui/layouts/dzs_canvas.layout", layer));
		m_HoverHint = new DZS_PointerHint(layer);
		m_SelPlate = new DZS_PointerHint(layer);
		m_Esc = new DZS_PSpawnsEsc();
		m_Esc.m_P = this;
		m_Kernel.GetScreen().AddEscHandler(m_Esc, 87);
	}

	override void OnSessionEnd()
	{
		SetOn(false);
		Reset();
		m_Figures.Clear();
		if (m_Canvas)
			m_Canvas.Unlink();
		m_Canvas = null;
		m_HoverHint = null;
		m_SelPlate = null;
		m_World = false;
	}

	override void OnShownInstanceChanged(DZS_Instance inst)
	{
		SetOn(false);
		Reset();
		m_Base = null;
		m_BaseFor = "";
		m_Load = null;
		m_ViewVer = -1;
		m_Points.Clear();
		m_Groups.Clear();
		m_GroupByKey.Clear();
		m_GroupKeys.Clear();
		m_Gen++;
		m_PtsGen++;
		if (inst)
			RestoreFromProject(inst);
	}

	override void OnOperationApplied(DZS_Instance inst, DZS_Operation op)
	{
		m_StateVer++;
	}

	// Figures parked, marks and hints gone (no project shown, another project, the session ends).
	protected void Reset()
	{
		m_Figures.ParkAll();
		DZS_MapMarks.Clear(LAYER);
		m_MarksGen = -1;
		m_PlanGen = -1;
		m_StacksGen = -1;
		m_Hover = "";
		m_ListHover = "";
		m_SelGroup = "";
		if (m_HoverHint)
			m_HoverHint.Hide();
		if (m_SelPlate)
			m_SelPlate.Hide();
		if (m_Canvas)
			m_Canvas.Clear();
	}

	// ---- opening ----

	// The layer's elements from project.plugins.pspawns when the project has none yet (a project just opened).
	protected void RestoreFromProject(DZS_Instance inst)
	{
		if (DZS_PSpawnsModel.Of(inst, DZS_PSpawnsModel.GROUP).Count() > 0 || DZS_PSpawnsModel.Of(inst, DZS_PSpawnsModel.POINT).Count() > 0 || DZS_PSpawnsModel.Of(inst, DZS_PSpawnsModel.GONE).Count() > 0)
			return;
		int v;
		string entries;
		if (!inst.GetCompanion(DZS_PROJECT_ID, DZS_LocalStore.GROUP_PLUGINS, v, entries))
			return;
		string text = DZS_ProjectSections.Stored(entries, DZS_PSpawnsModel.PLUGIN);
		if (text == "")
			return;
		string err;
		DZS_Json frag = DZS_Json.ParseText(text, err);
		if (!frag)
		{
			DZS_Log.Warn("pspawns: project.plugins.pspawns unreadable: " + err);
			return;
		}
		DZS_OpBuilder b = inst.BeginOperation(DZS_PSpawnsModel.OP, 1);
		DZS_PSpawnsModel.Restore(b, frag);
		DZS_Operation op = b.GetOperation();
		inst.SubmitSystem(op);
		DZS_Log.Info("pspawns: restored from the project file");
	}

	// ---- base and view ----

	// Outside the layer the base is only used when it is here already (no vanilla download for the figures alone).
	protected string BaseDir()
	{
		DZS_PatchPlugin pp = DZS_PatchPlugin.Cast(m_Kernel.GetPlugin("patcher"));
		if (!pp)
			return "";
		return pp.Applier().LayerBase(m_On);
	}

	void View(DZS_Instance inst)
	{
		string dir = BaseDir();
		bool loadingThis = m_Load && m_Load.m_Dir == dir;
		if (!loadingThis && (!m_Base || dir != m_BaseFor))
		{
			m_Load = new DZS_PSpawnsLoad(dir);
			loadingThis = true;
		}
		if (loadingThis)
		{
			DZS_PSpawnsBase b = m_Load.Step(LOAD_MS);
			if (!b)
				return;
			m_Base = b;
			m_BaseFor = dir;
			m_ViewVer = -1;
			DZS_Log.Info("pspawns: base " + dir + ", " + b.m_Groups.Count() + " groups, " + b.m_Points.Count() + " points, read in " + m_Load.m_Frames + " frames, slowest " + m_Load.m_Slowest + " ms");
			m_Load = null;
		}
		if (m_ViewVer == m_StateVer)
			return;
		m_ViewVer = m_StateVer;
		m_Base.Effective(inst, m_Groups, m_Points);
		m_GroupByKey.Clear();
		m_GroupKeys.Clear();
		foreach (DZS_PSpawnGroup g : m_Groups)
		{
			if (g.m_Gone || m_GroupByKey.Contains(g.Key()))
				continue;
			m_GroupByKey.Set(g.Key(), g);
			m_GroupKeys.Insert(g.Key());
		}
		m_GroupKeys.Sort();
		m_Gen++;
		m_PtsGen++;
		if (m_Sel != "" && !PointOf(m_Sel))
			m_Sel = "";
		if (m_SelGroup != "" && !m_GroupByKey.Contains(m_SelGroup))
			m_SelGroup = "";
	}

	bool HasBase()
	{
		return m_Base && m_BaseFor != "";
	}

	bool Loading()
	{
		return m_Load != null;
	}

	// The groups shown, by key ("<section>:<name>"), sorted.
	array<string> GroupKeys()
	{
		return m_GroupKeys;
	}

	DZS_PSpawnGroup GroupOf(string key)
	{
		return m_GroupByKey.Get(key);
	}

	int GroupsShown()
	{
		int n = 0;
		foreach (string gk : m_GroupKeys)
		{
			if (m_GroupByKey.Get(gk).m_Name != "")
				n++;
		}
		return n;
	}

	DZS_PSpawnPoint PointOf(string key)
	{
		if (key == "")
			return null;
		Stacks();
		return m_ByKey.Get(key);
	}

	// ---- stacks: points on the same spot share one figure ----

	protected void Stacks()
	{
		if (m_StacksGen == m_PtsGen)
			return;
		m_StacksGen = m_PtsGen;
		m_Stacks.Clear();
		m_StackOrder.Clear();
		m_StackOf.Clear();
		m_ByKey.Clear();
		foreach (DZS_PSpawnPoint p : m_Points)
		{
			if (p.m_Gone)
				continue;
			string sk = Math.Round(p.m_X).ToString() + ":" + Math.Round(p.m_Z).ToString();
			array<DZS_PSpawnPoint> st = m_Stacks.Get(sk);
			if (!st)
			{
				st = new array<DZS_PSpawnPoint>();
				m_Stacks.Set(sk, st);
				m_StackOrder.Insert(sk);
			}
			st.Insert(p);
			string key = p.Key();
			m_StackOf.Set(key, sk);
			m_ByKey.Set(key, p);
		}
	}

	string StackOf(DZS_PSpawnPoint p)
	{
		Stacks();
		return m_StackOf.Get(p.Key());
	}

	int StackSize(DZS_PSpawnPoint p)
	{
		Stacks();
		array<DZS_PSpawnPoint> st = m_Stacks.Get(m_StackOf.Get(p.Key()));
		if (!st)
			return 1;
		return st.Count();
	}

	string HereText(int n)
	{
		string word = DZS_Texts.Pick(" Punkte hier", " points here");
		string r = n.ToString() + word;
		return r;
	}

	static string PointsText(int pts)
	{
		string r;
		if (pts == 1)
			r = DZS_Texts.Pick("1 Punkt", "1 point");
		else
		{
			string word = DZS_Texts.Pick(" Punkte", " points");
			r = pts.ToString() + word;
		}
		return r;
	}

	protected DZS_PSpawnPoint FirstOf(string stack)
	{
		array<DZS_PSpawnPoint> st = m_Stacks.Get(stack);
		if (!st || st.Count() == 0)
			return null;
		return st[0];
	}

	DZS_PSpawnFigure FigureOf(DZS_PSpawnPoint p)
	{
		if (!p)
			return null;
		return m_Figures.Of(StackOf(p));
	}

	// ---- figures ----

	bool MarkersSwitch()
	{
		return m_Kernel.GetSettings().GetBool("pspawns.markers", false);
	}

	bool FiguresEverywhere()
	{
		return m_Kernel.GetSettings().GetBool("pspawns.figures", true);
	}

	void FlipSetting(string key, bool was)
	{
		m_Kernel.GetSettings().Set(key, DZS_Json.Boolean(!was));
		m_PlanGen = -1;
		DZS_Log.Info("pspawns: " + key + " " + DZS_Str.Bool(!was));
	}

	protected bool ShowFigures()
	{
		return m_On || FiguresEverywhere();
	}

	// A figure class and a facing that stay the same for a spot.
	protected static int Spot(string stack)
	{
		int h = 7;
		for (int i = 0; i < stack.Length(); i++)
			h = (h * 31 + stack.Get(i).ToAscii()) % 100003;
		return h;
	}

	// Which figures stand now: per stack within 1000 m (one already standing stays up to 1100 m), the nearest 80.
	protected void Plan()
	{
		Stacks();
		m_PlanGen = m_PtsGen;
		m_PlanOn = ShowFigures();
		array<ref DZS_PSpawnFigure> want = new array<ref DZS_PSpawnFigure>();
		if (!m_PlanOn)
		{
			m_Figures.Plan(want);
			return;
		}
		vector cam = GetGame().GetCurrentCameraPosition();
		array<string> order = new array<string>();
		map<string, vector> at = new map<string, vector>();
		foreach (string sk : m_StackOrder)
		{
			DZS_PSpawnPoint p = FirstOf(sk);
			vector w = Ground(p.m_X, p.m_Z);
			float d = vector.Distance(w, cam);
			if (d > DZS_PSpawnFigures.RANGE_OUT || (d > DZS_PSpawnFigures.RANGE_IN && !m_Figures.Of(sk)))
				continue;
			int dm = d * 10;
			string ds = dm.ToString();
			while (ds.Length() < 6)
				ds = "0" + ds;
			order.Insert(ds + "|" + sk);
			at.Set(sk, w);
		}
		order.Sort();
		array<string> classes = DZS_PSpawnFigures.Classes();
		foreach (string o : order)
		{
			if (want.Count() >= DZS_PSpawnFigures.MAX)
				break;
			string stack = o.Substring(7, o.Length() - 7);
			DZS_PSpawnPoint first = FirstOf(stack);
			int spot = Spot(stack);
			string cls = classes[spot % classes.Count()];
			if (m_Figures.Failed(cls))
				cls = classes[0];
			if (m_Figures.Failed(cls))
				continue;
			DZS_PSpawnFigure f = new DZS_PSpawnFigure();
			f.m_Stack = stack;
			f.m_Cls = cls;
			f.m_Pos = at.Get(stack);
			int yaw = spot % 360;
			f.m_A = yaw;
			f.m_Key = stack + "|" + cls + "|" + first.m_X + ":" + first.m_Z;
			want.Insert(f);
		}
		m_Figures.Plan(want);
	}

	protected void Figures(float dt)
	{
		m_PlanWait -= dt;
		if (m_PlanWait <= 0 || m_PlanGen != m_PtsGen || m_PlanOn != ShowFigures())
		{
			m_PlanWait = PLAN_EVERY;
			Plan();
		}
		m_Figures.Step();
	}

	// ---- on and off ----

	void SetOn(bool on)
	{
		if (on == m_On)
			return;
		DZS_UiRegistry ui = m_Kernel.GetUi();
		if (on)
		{
			DZS_Layers.Only(LAYER);
			DZS_LootPlugin lp = DZS_LootPlugin.Cast(m_Kernel.GetPlugin("loot"));
			if (lp && lp.m_Editor && lp.m_Editor.IsOn())
				lp.m_Editor.Stop("");
			DZS_BrushPlugin brush = DZS_BrushPlugin.Cast(m_Kernel.GetPlugin("brush"));
			if (brush && brush.m_On)
				brush.SetOn(false);
			DZS_CatalogApi cat = DZS_CatalogApi.Get();
			if (cat)
				cat.DropHand();
			DZS_SelectionApi sel = DZS_SelectionApi.Get();
			if (sel)
			{
				array<string> none = new array<string>();
				sel.SetSelection(none);
			}
			m_On = true;
			m_Sel = "";
			m_SelGroup = "";
			m_PlaceKey = "";
			m_Kernel.SetSceneTool(TOOL);
			m_Kernel.ClaimSceneState(true);
			ui.SetOverride(m_Override);
			ui.SetPanelShown(LIST, true);
			ui.SetPanelShown(PANEL, true);
			ui.SetPanelShown("properties.panel", false);
			DZS_Instance inst = m_Kernel.GetShown();
			if (inst)
				View(inst);
			if (!HasBase() && !Loading())
				m_Kernel.GetScreen().ShowMessage("pspawns.base", "warning", DZS_Texts.Pick("Keine Basis geladen – im Menü Projekt „Auf Missionsordner anwenden …“ eine Basis wählen oder Vanilla laden", "No base loaded – choose a base or fetch vanilla under Project › Apply to mission folder …"), 8.0);
			DZS_Log.Info("pspawns: layer on");
		}
		else
		{
			m_On = false;
			m_Drag = false;
			m_PlaceKey = "";
			m_Sel = "";
			m_SelGroup = "";
			m_Kernel.SetSceneTool("");
			m_Kernel.ClaimSceneState(false);
			ui.SetSceneState("none");
			ui.SetOverride(null);
			ui.SetPanelShown(LIST, false);
			ui.SetPanelShown(PANEL, false);
			ui.SetPanelShown("properties.panel", true);
			m_Kernel.GetScreen().SetHint(LAYER, 30, "");
			if (m_SelPlate)
				m_SelPlate.Hide();
			if (m_Canvas)
				m_Canvas.Clear();
			DZS_Log.Info("pspawns: layer off");
		}
		m_Gen++;
		DZS_Layers.Sync();
	}

	void Arm(string key, bool drag)
	{
		m_PlaceKey = key;
		m_PlaceDrag = drag && key != "";
		m_Gen++;
		DZS_Log.Info("pspawns: armed '" + key + "' drag " + DZS_Str.Bool(drag));
	}

	int ColorOf(DZS_PSpawnPoint p)
	{
		if (p.m_Kept)
			return DZS_Color.Get("info");
		if (p.m_Own)
			return DZS_Color.Get("success");
		if (p.m_Moved)
			return DZS_Color.Get("warning");
		return DZS_Color.Get("accent");
	}

	void Select(string key)
	{
		m_Sel = key;
		if (key != "")
		{
			m_SelGroup = "";
			DZS_PSpawnPoint p = PointOf(key);
			if (p)
				m_Open.Set(p.GroupKey(), true);
		}
		m_Gen++;
	}

	void SelectGroup(string gk)
	{
		m_SelGroup = gk;
		if (gk != "")
			m_Sel = "";
		m_Gen++;
	}

	bool IsOpen(string gk)
	{
		return m_Open.Get(gk);
	}

	void SetOpen(string gk, bool open)
	{
		m_Open.Set(gk, open);
		m_Gen++;
	}

	DZS_PSpawnPoint Selected()
	{
		if (m_Sel == "")
			return null;
		return PointOf(m_Sel);
	}

	DZS_PSpawnPoint NearestOf(string gk)
	{
		vector cam = GetGame().GetCurrentCameraPosition();
		DZS_PSpawnPoint best = null;
		float bestD = 1e12;
		foreach (DZS_PSpawnPoint p : m_Points)
		{
			if (p.m_Gone || p.GroupKey() != gk)
				continue;
			float d = vector.DistanceSq(Vector(p.m_X, cam[1], p.m_Z), cam);
			if (d < bestD)
			{
				bestD = d;
				best = p;
			}
		}
		return best;
	}

	// Into the layer with the point selected (a double click on its figure in another layer, or on the map).
	void GoTo(string key, bool fly)
	{
		if (!m_On)
			SetOn(true);
		DZS_PSpawnPoint p = PointOf(key);
		if (!p)
			return;
		Select(key);
		if (fly)
			DZS_LayerRay.Focus(p.m_X, p.m_Z, 8);
		DZS_Log.Info("pspawns: go to " + key);
	}

	// ---- every frame ----

	override void OnUpdate(float dt)
	{
		if (!m_World)
			return;
		DZS_Instance inst = m_Kernel.GetShown();
		DZS_Screen scr = m_Kernel.GetScreen();
		if (!inst || scr.IsHome())
		{
			if (m_On)
				SetOn(false);
			if (m_Figures.Count() > 0 || m_MarksGen >= 0)
				Reset();
			return;
		}
		View(inst);
		if (!m_Base)
			return;
		Stacks();
		Figures(dt);
		MapMarks();
		if (!m_On)
		{
			OtherLayer(scr);
			return;
		}
		DZS_CatalogApi cat = DZS_CatalogApi.Get();
		if (cat && cat.GetHand() != "")
			cat.DropHand();
		if (m_Sel != "")
			m_Kernel.GetUi().SetSceneState("selection");
		else
			m_Kernel.GetUi().SetSceneState("none");
		LayerInput(inst, scr);
		DZS_PanelInfo li = m_Kernel.GetUi().GetPanel(LIST);
		if (li)
			li.m_Meta = PointsShown().ToString();
		Draw(scr);
		string hint;
		if (m_PlaceKey.IndexOf("new:") == 0)
			hint = DZS_Texts.Pick("Klick in die Szene legt eine neue Gruppe mit ihrem ersten Punkt an · Esc bricht ab", "Click in the scene to add a new group with its first point · Esc cancels");
		else if (m_PlaceKey != "")
			hint = DZS_Texts.Pick("Klick in die Szene setzt einen Spawnpunkt · Esc bricht ab", "Click in the scene to add a spawn point · Esc cancels");
		else if (Selected() && Selected().m_Kept)
			hint = DZS_KeptBlocks.ReadOnlyTitle() + " · " + DZS_KeptBlocks.ReadOnlyHint();
		else if (m_Sel == "")
			hint = DZS_Texts.Pick("Figur anklicken wählt ihren Spawnpunkt · Alt halten: alle Spawns zeigen · links eine Gruppe wählen und in die Szene setzen", "Click a figure to select its spawn point · hold Alt: show all spawns · pick a group on the left and place it in the scene");
		else
			hint = DZS_Texts.Pick("Ziehen verschiebt · Entf entfernt · Esc hebt die Auswahl auf · Alt halten: alle Spawns zeigen", "Drag to move · Del removes · Esc clears the selection · hold Alt: show all spawns");
		scr.SetHint(LAYER, 30, hint);
	}

	int PointsShown()
	{
		int n = 0;
		foreach (DZS_PSpawnPoint p : m_Points)
		{
			if (!p.m_Gone)
				n++;
		}
		return n;
	}

	int PointsOf(string gk)
	{
		int n = 0;
		foreach (DZS_PSpawnPoint p : m_Points)
		{
			if (!p.m_Gone && p.GroupKey() == gk)
				n++;
		}
		return n;
	}

	protected vector Ground(float x, float z)
	{
		return Vector(x, GetGame().SurfaceY(x, z), z);
	}

	protected vector PointerDir(DZS_Screen scr)
	{
		if (!scr.IsCursorVisible())
			return GetGame().GetCurrentCameraDirection();
		return GetGame().GetPointerDirection();
	}

	protected bool Blocked(DZS_Screen scr)
	{
		return scr.HasDialog() || scr.HasKeyboardOwner("map") || scr.HasKeyboardOwner("menu") || scr.HasKeyboardOwner("fullsearch");
	}

	// The stack whose figure is the front thing under the pointer (nothing of the world nearer on the ray), or "".
	protected string FigureUnderPointer(DZS_Screen scr)
	{
		if (m_Figures.Count() == 0)
			return "";
		vector from = GetGame().GetCurrentCameraPosition();
		vector dir = PointerDir(scr);
		float t;
		string sk = m_Figures.Under(from, dir, t);
		if (sk == "")
			return "";
		array<Object> none = new array<Object>();
		array<ref DZS_RayHit> hits = DZS_Rays.Ray(from, dir, t + 0.5, none);
		if (hits.Count() > 0 && hits[0].m_Dist < t - 0.3)
			return "";
		return sk;
	}

	protected bool MarkersOn(DZS_Screen scr)
	{
		if (MarkersSwitch())
			return true;
		return DZS_UiRegistry.ModDown("Alt") && !Blocked(scr) && !scr.HasKeyboardOwner("field");
	}

	protected bool DotCandidate(DZS_PSpawnPoint p, bool all)
	{
		if (p.m_Gone)
			return false;
		if (all)
			return true;
		if (m_SelGroup != "" && p.GroupKey() == m_SelGroup)
			return true;
		return p == m_SelP || p == m_HoverP || p == m_ListP;
	}

	protected bool DotShown(DZS_PSpawnPoint p, bool all, float dist)
	{
		if (all && dist <= 2500)
			return true;
		if (m_SelGroup != "" && p.GroupKey() == m_SelGroup)
			return true;
		if (p == m_SelP || p == m_HoverP || p == m_ListP)
			return !FigureOf(p);
		return false;
	}

	protected void Specials()
	{
		m_SelP = PointOf(m_Sel);
		m_HoverP = PointOf(m_Hover);
		m_ListP = PointOf(m_ListHover);
	}

	// The nearest shown dot within 14 px of the mouse.
	protected string PickDot(float mx, float my, bool all)
	{
		string best = "";
		float bestD = DZS_Scale.Px(14);
		vector cam = GetGame().GetCurrentCameraPosition();
		Specials();
		foreach (DZS_PSpawnPoint p : m_Points)
		{
			if (!DotCandidate(p, all))
				continue;
			vector w = Ground(p.m_X, p.m_Z) + "0 0.8 0";
			if (!DotShown(p, all, vector.Distance(w, cam)))
				continue;
			vector s = DZS_PlaceMath.Project(w);
			if (s[2] <= 0.5)
				continue;
			float d = Math.Sqrt((s[0] - mx) * (s[0] - mx) + (s[1] - my) * (s[1] - my));
			if (d < bestD)
			{
				bestD = d;
				best = p.Key();
			}
		}
		return best;
	}

	// Another layer: a figure under the pointer names its point and that it is edited in Player spawns; a double click
	// goes there.
	protected void OtherLayer(DZS_Screen scr)
	{
		m_Hover = "";
		bool lmb = DZS_UiRegistry.KeyDown("MouseLeft");
		bool lDown = lmb && !m_LmbWas;
		m_LmbWas = lmb;
		string sk = "";
		DZS_CatalogApi cat = DZS_CatalogApi.Get();
		DZS_Layer cur = DZS_Layers.Current();
		bool armed = cur && cur.Armed() != "";
		bool hand = cat && cat.GetHand() != "";
		if (m_PlanOn && !Blocked(scr) && scr.IsCursorVisible() && scr.IsPointerOverScene() && !hand && !armed && (!lmb || lDown))
			sk = FigureUnderPointer(scr);
		DZS_PSpawnPoint p = null;
		if (sk != "")
			p = FirstOf(sk);
		ClearCanvas();
		if (!p || scr.HasKeyboardOwner("map"))
		{
			m_HoverHint.Hide();
			return;
		}
		m_Hover = p.Key();
		DZS_Scenery.s_PointerOn = true;
		if (lDown && !scr.IsMouseSwallowed())
		{
			float now = GetGame().GetTickTime();
			if (now - m_ClickAt < 0.4 && m_ClickStack == sk)
			{
				m_ClickAt = -10;
				GoTo(m_Hover, false);
				return;
			}
			m_ClickAt = now;
			m_ClickStack = sk;
		}
		DrawFrame("ps:h:" + sk, m_Figures.Of(sk), false);
		if (m_Canvas)
			DZS_WorldLines.Flush(m_Canvas);
		int mx, my;
		GetMousePos(mx, my);
		array<string> lines = new array<string>();
		lines.Insert(DZS_Texts.Pick("Spieler-Spawnpunkt – in der Ebene Spieler-Spawns bearbeiten (Doppelklick)", "Player spawn point – edit it in the Player spawns layer (double click)"));
		int n = StackSize(p);
		if (n > 1)
		{
			string here = HereText(n);
			lines.Insert(here);
		}
		string title = DZS_PSpawnsBase.GroupTitle(p.m_Section, p.m_Group);
		m_HoverHint.Show(title, lines, mx, my);
	}

	protected void LayerInput(DZS_Instance inst, DZS_Screen scr)
	{
		bool blocked = Blocked(scr);
		bool over = !blocked && (!scr.IsCursorVisible() || scr.IsPointerOverScene());
		bool lmb = DZS_UiRegistry.KeyDown("MouseLeft");
		bool lDown = lmb && !m_LmbWas;
		bool lUp = !lmb && m_LmbWas;
		m_LmbWas = lmb;
		int mx, my;
		GetMousePos(mx, my);
		vector from = GetGame().GetCurrentCameraPosition();
		vector dir = PointerDir(scr);
		m_Hover = "";
		string hoverStack = "";
		if (over && !m_Drag && m_PlaceKey == "")
		{
			m_Hover = PickDot(mx, my, MarkersOn(scr));
			if (m_Hover == "")
			{
				hoverStack = FigureUnderPointer(scr);
				DZS_PSpawnPoint first = FirstOf(hoverStack);
				if (first)
				{
					m_Hover = first.Key();
					DZS_PSpawnPoint cur = Selected();
					if (cur && StackOf(cur) == hoverStack)
						m_Hover = m_Sel;
				}
			}
		}
		if (m_PlaceDrag && lUp)
		{
			vector dropAt;
			string dropKey = m_PlaceKey;
			Arm("", false);
			if (over && DZS_LayerRay.Ground(from, dir, dropAt))
				PlaceAt(inst, dropKey, dropAt);
			return;
		}
		if (lDown && over && !scr.IsMouseSwallowed())
		{
			if (m_PlaceKey != "" && !m_PlaceDrag)
			{
				vector clickAt;
				string clickKey = m_PlaceKey;
				Arm("", false);
				if (DZS_LayerRay.Ground(from, dir, clickAt))
					PlaceAt(inst, clickKey, clickAt);
				return;
			}
			m_Cycle = false;
			if (m_Hover != "" && m_Hover == m_Sel && hoverStack != "")
				m_Cycle = m_Stacks.Get(hoverStack).Count() > 1;
			if (m_Hover != m_Sel)
				Select(m_Hover);
			m_Press = m_Hover != "";
			m_PressX = mx;
			m_PressY = my;
		}
		if (m_Press && lmb && !m_Drag && Selected() && !Selected().m_Kept && (Math.AbsFloat(mx - m_PressX) > 4 || Math.AbsFloat(my - m_PressY) > 4))
		{
			m_Drag = true;
			m_Cycle = false;
		}
		DZS_PSpawnPoint sp = Selected();
		vector to;
		if (m_Drag && sp && DZS_LayerRay.Ground(from, dir, to))
			m_Figures.Carry(StackOf(sp), to);
		if (m_Drag && !lmb)
		{
			m_Drag = false;
			m_Press = false;
			if (sp)
				m_Figures.Drop(StackOf(sp));
			if (sp && DZS_LayerRay.Ground(from, dir, to))
				MovePoint(inst, sp, to[0], to[2]);
		}
		if (lUp && m_Cycle)
		{
			m_Cycle = false;
			NextInStack();
		}
		if (!lmb)
			m_Press = false;
	}

	protected void NextInStack()
	{
		DZS_PSpawnPoint p = Selected();
		if (!p)
			return;
		array<DZS_PSpawnPoint> st = m_Stacks.Get(StackOf(p));
		if (!st || st.Count() < 2)
			return;
		int at = st.Find(p);
		Select(st[(at + 1) % st.Count()].Key());
		DZS_Log.Info("pspawns: next point here " + m_Sel);
	}

	// ---- drawing ----

	protected void DrawFrame(string key, DZS_PSpawnFigure f, bool selected)
	{
		if (!f || !f.m_Obj)
			return;
		array<vector> corners = new array<vector>();
		DZS_PSpawnFigures.Corners(f, corners);
		int accent = DZS_Color.Get("accent");
		if (selected)
		{
			DZS_WorldLines.Frame(key, corners, Math.Max(2, DZS_Scale.Px(2)), accent, 0, DZS_WorldLines.PRIO_NOW);
			return;
		}
		int half = (accent & 0x00FFFFFF) | (128 << 24);
		DZS_WorldLines.Frame(key, corners, Math.Max(1, DZS_Scale.Px(1)), half, 0, DZS_WorldLines.PRIO_NOW);
	}

	// A ring on the ground around a figure.
	protected void GroundRing(DZS_PSpawnFigure f, int color)
	{
		float r = 0.9;
		vector mid = f.m_Obj.GetPosition();
		float w = Math.Max(2, DZS_Scale.Px(2));
		int segs = 24;
		vector prev;
		bool havePrev = false;
		for (int i = 0; i <= segs; i++)
		{
			float a = Math.PI2 * i / segs;
			float x = mid[0] + Math.Cos(a) * r;
			float z = mid[2] + Math.Sin(a) * r;
			vector p = Vector(x, GetGame().SurfaceY(x, z) + 0.08, z);
			if (havePrev && DZS_WorldLines.Depth(prev) > DZS_WorldLines.NEAR && DZS_WorldLines.Depth(p) > DZS_WorldLines.NEAR)
			{
				vector s0 = DZS_PlaceMath.Project(prev);
				vector s1 = DZS_PlaceMath.Project(p);
				DZS_Clip.Line(m_Canvas, s0[0], s0[1], s1[0], s1[1], w, color);
			}
			prev = p;
			havePrev = true;
		}
	}

	protected void ClearCanvas()
	{
		if (!m_Canvas)
			return;
		m_Canvas.Clear();
		int sw, sh;
		GetScreenSize(sw, sh);
		DZS_W.Place(m_Canvas, 0, 0, sw, sh);
	}

	protected void Draw(DZS_Screen scr)
	{
		if (!m_Canvas)
			return;
		ClearCanvas();
		if (scr.IsUiHidden() || scr.HasKeyboardOwner("map"))
		{
			m_HoverHint.Hide();
			m_SelPlate.Hide();
			return;
		}
		vector cam = GetGame().GetCurrentCameraPosition();
		bool all = MarkersOn(scr);
		DZS_PSpawnPoint sel = Selected();
		DZS_PSpawnFigure selFig = null;
		if (sel && !m_Drag)
			selFig = FigureOf(sel);
		DZS_PSpawnPoint hov = PointOf(m_Hover);
		DZS_PSpawnFigure hovFig = FigureOf(hov);
		if (hovFig && hovFig != selFig)
			DrawFrame("ps:h:" + hovFig.m_Stack, hovFig, false);
		DZS_PSpawnFigure listFig = FigureOf(PointOf(m_ListHover));
		if (listFig && listFig != selFig && listFig != hovFig)
			DrawFrame("ps:l:" + listFig.m_Stack, listFig, true);
		if (selFig)
			DrawFrame("ps:s:" + selFig.m_Stack, selFig, true);
		DZS_WorldLines.Flush(m_Canvas);
		if (selFig)
			GroundRing(selFig, DZS_Color.Get("accent"));
		array<DZS_PSpawnPoint> off = new array<DZS_PSpawnPoint>();
		Specials();
		foreach (DZS_PSpawnPoint p : m_Points)
		{
			if (!DotCandidate(p, all))
				continue;
			vector w = Ground(p.m_X, p.m_Z) + "0 0.8 0";
			float dist = vector.Distance(w, cam);
			if (!DotShown(p, all, dist))
				continue;
			if (m_SelGroup != "" && p.GroupKey() == m_SelGroup && !OnScreen(w, scr))
				off.Insert(p);
			float d = DZS_Scale.Px(9);
			if (dist > 800)
				d = DZS_Scale.Px(6);
			bool ring = false;
			if (p == m_SelP || p == m_HoverP || p == m_ListP)
			{
				d = DZS_Scale.Px(16);
				ring = true;
			}
			if (m_Drag && p == m_SelP)
			{
				vector to;
				if (DZS_LayerRay.Ground(GetGame().GetCurrentCameraPosition(), PointerDir(scr), to))
					w = to + "0 0.8 0";
			}
			DZS_WorldLines.Dot(m_Canvas, w, d, ColorOf(p), ring);
		}
		EdgeArrows(off, scr);
		SelLabel(sel, selFig);
		HoverHint(hov);
	}

	protected bool OnScreen(vector w, DZS_Screen scr)
	{
		vector s = DZS_PlaceMath.Project(w);
		if (s[2] <= 0.5)
			return false;
		float x, y, rw, rh;
		scr.GetSceneRect(x, y, rw, rh);
		return s[0] >= x && s[0] <= x + rw && s[1] >= y && s[1] <= y + rh;
	}

	// Arrows at the edge of the scene towards the nearest points of the selected group out of view.
	protected void EdgeArrows(array<DZS_PSpawnPoint> off, DZS_Screen scr)
	{
		if (off.Count() == 0)
			return;
		vector cam = GetGame().GetCurrentCameraPosition();
		vector fwd = GetGame().GetCurrentCameraDirection();
		float hl = Math.Sqrt(fwd[0] * fwd[0] + fwd[2] * fwd[2]);
		vector right = "1 0 0";
		if (hl > 0.0001)
			right = Vector(fwd[2] / hl, 0, -fwd[0] / hl);
		vector up = right * fwd;
		if (up[1] < 0)
			up = -up;
		float rx, ry, rw, rh;
		scr.GetSceneRect(rx, ry, rw, rh);
		float inset = DZS_Scale.Px(28);
		float x0 = rx + inset;
		float y0 = ry + inset;
		float x1 = rx + rw - inset;
		float y1 = ry + rh - inset;
		float cx = (x0 + x1) * 0.5;
		float cy = (y0 + y1) * 0.5;
		array<string> order = new array<string>();
		for (int i = 0; i < off.Count(); i++)
		{
			int dm = vector.Distance(Vector(off[i].m_X, cam[1], off[i].m_Z), cam);
			string ds = dm.ToString();
			while (ds.Length() < 7)
				ds = "0" + ds;
			order.Insert(ds + "|" + i);
		}
		order.Sort();
		int color = DZS_Color.Get("accent");
		for (int k = 0; k < order.Count() && k < ARROWS; k++)
		{
			string o = order[k];
			DZS_PSpawnPoint p = off[o.Substring(8, o.Length() - 8).ToInt()];
			vector w = Ground(p.m_X, p.m_Z) + "0 0.8 0";
			vector rel = w - cam;
			float dx, dy;
			vector s = DZS_PlaceMath.Project(w);
			if (s[2] > 0.5)
			{
				dx = s[0] - cx;
				dy = s[1] - cy;
			}
			else
			{
				dx = vector.Dot(rel, right);
				dy = -vector.Dot(rel, up);
				if (Math.AbsFloat(dx) + Math.AbsFloat(dy) < 0.001)
					dy = 1;
			}
			float len = Math.Sqrt(dx * dx + dy * dy);
			dx /= len;
			dy /= len;
			float t = 1e9;
			if (dx > 0.0001)
				t = Math.Min(t, (x1 - cx) / dx);
			if (dx < -0.0001)
				t = Math.Min(t, (x0 - cx) / dx);
			if (dy > 0.0001)
				t = Math.Min(t, (y1 - cy) / dy);
			if (dy < -0.0001)
				t = Math.Min(t, (y0 - cy) / dy);
			float size = DZS_Scale.Px(24);
			int col = color;
			if (k > 0)
			{
				size = DZS_Scale.Px(16);
				col = (color & 0x00FFFFFF) | (170 << 24);
			}
			EdgeArrow(cx + dx * t, cy + dy * t, dx, dy, size, col);
		}
	}

	protected void EdgeArrow(float x, float y, float dx, float dy, float size, int color)
	{
		float bx = x - dx * size;
		float by = y - dy * size;
		float nx = -dy * size * 0.55;
		float ny = dx * size * 0.55;
		int steps = 8;
		for (int i = 0; i <= steps; i++)
		{
			float f = i;
			f = f * 2 / steps - 1;
			DZS_Clip.Line(m_Canvas, x, y, bx + nx * f, by + ny * f, Math.Max(2, DZS_Scale.Px(2)), color);
		}
	}

	// The selected point's label above its figure (or its dot).
	protected void SelLabel(DZS_PSpawnPoint sel, DZS_PSpawnFigure fig)
	{
		if (!sel || m_Drag)
		{
			m_SelPlate.Hide();
			return;
		}
		vector top = Ground(sel.m_X, sel.m_Z) + "0 1.6 0";
		if (fig && fig.m_Obj)
			top = fig.m_Obj.GetPosition() + "0 2.2 0";
		float sx, sy;
		if (!DZS_PlaceMath.ToScreen(top, sx, sy))
		{
			m_SelPlate.Hide();
			return;
		}
		array<string> lines = new array<string>();
		string where = "x " + Math.Round(sel.m_X) + " · z " + Math.Round(sel.m_Z);
		if (sel.m_Kept)
			where += DZS_Texts.Pick(" · außerhalb angelegt", " · made outside");
		else if (sel.m_Own)
			where += DZS_Texts.Pick(" · eigener Punkt", " · own point");
		else if (sel.m_Moved)
			where += DZS_Texts.Pick(" · verschoben", " · moved");
		lines.Insert(where);
		int n = StackSize(sel);
		if (n > 1)
		{
			string here = HereText(n);
			string again = DZS_Texts.Pick(" · erneut klicken wechselt", " · click again for the next");
			lines.Insert(here + again);
		}
		float lineH = DZS_Font.WidgetHeight(DZS_Font.READ, 13) + DZS_Scale.Px(4);
		float h = DZS_Scale.Px(16) + lineH * (1 + lines.Count());
		string title = DZS_PSpawnsBase.GroupTitle(sel.m_Section, sel.m_Group);
		m_SelPlate.Show(title, lines, sx - DZS_Scale.Px(16), sy - h - DZS_Scale.Px(8), false);
	}

	protected void HoverHint(DZS_PSpawnPoint hov)
	{
		if (!hov || hov.Key() == m_Sel || m_Drag)
		{
			m_HoverHint.Hide();
			return;
		}
		int mx, my;
		GetMousePos(mx, my);
		array<string> lines = new array<string>();
		int n = StackSize(hov);
		if (n > 1)
		{
			string here = HereText(n);
			lines.Insert(here);
		}
		string title = DZS_PSpawnsBase.GroupTitle(hov.m_Section, hov.m_Group);
		m_HoverHint.Show(title, lines, mx, my);
	}

	// The map shows every player spawn point, the selected group larger, the selected point with a ring.
	protected void MapMarks()
	{
		if (m_MarksGen == m_PtsGen && m_MarksSel == m_Sel && m_MarksGroup == m_SelGroup)
			return;
		m_MarksGen = m_PtsGen;
		m_MarksSel = m_Sel;
		m_MarksGroup = m_SelGroup;
		array<ref DZS_MapMark> marks = new array<ref DZS_MapMark>();
		foreach (DZS_PSpawnPoint p : m_Points)
		{
			if (p.m_Gone)
				continue;
			DZS_MapMark m = new DZS_MapMark();
			m.m_Id = p.Key();
			m.m_X = p.m_X;
			m.m_Z = p.m_Z;
			m.m_Color = ColorOf(p);
			m.m_Size = 6;
			if (m_SelGroup != "" && p.GroupKey() == m_SelGroup)
				m.m_Size = 10;
			if (m.m_Id == m_Sel)
			{
				m.m_Ring = true;
				m.m_Size = 12;
			}
			string title = DZS_PSpawnsBase.GroupTitle(p.m_Section, p.m_Group);
			m.m_Tip = title + " · x " + Math.Round(p.m_X) + " · z " + Math.Round(p.m_Z);
			marks.Insert(m);
		}
		DZS_MapMarks.Set(LAYER, marks, m_MapOwner);
	}

	// ---- for tests (projtest "pspawns …") ----

	string StatusLine()
	{
		string s = "on " + DZS_Str.Bool(m_On) + " base '" + m_BaseFor + "' loading " + DZS_Str.Bool(Loading()) + " groups " + m_GroupKeys.Count() + " points " + PointsShown() + " stacks " + m_Stacks.Count();
		s += " figures " + m_Figures.Numbers() + ", waiting " + m_Figures.Waiting();
		s += " sel '" + m_Sel + "' group '" + m_SelGroup + "' hover '" + m_Hover + "'";
		return s;
	}

	// The point of the figure nearest to the camera, selected.
	string SelectNearest()
	{
		vector cam = GetGame().GetCurrentCameraPosition();
		string best = "";
		float bestD = 1e12;
		foreach (string sk, DZS_PSpawnFigure f : m_Figures.m_Built)
		{
			float d = vector.Distance(f.m_Pos, cam);
			if (d < bestD && FirstOf(sk))
			{
				bestD = d;
				best = FirstOf(sk).Key();
			}
		}
		Select(best);
		return best;
	}

	// Moves the selected point by dx/dz metres; the key of the moved point.
	string TestMove(float dx, float dz)
	{
		DZS_Instance inst = m_Kernel.GetShown();
		DZS_PSpawnPoint p = Selected();
		if (!inst || !p)
			return "";
		MovePoint(inst, p, p.m_X + dx, p.m_Z + dz);
		return m_Sel;
	}

	// A new point of a group ("<section>:<name>", or "new:<section>" for a new group) dx/dz from the camera.
	string TestAdd(string key, float dx, float dz)
	{
		DZS_Instance inst = m_Kernel.GetShown();
		if (!inst)
			return "";
		vector cam = GetGame().GetCurrentCameraPosition();
		string k = key;
		if (k.IndexOf("new:") != 0)
			k = "g:" + k;
		PlaceAt(inst, k, Vector(cam[0] + dx, 0, cam[2] + dz));
		return m_Sel;
	}

	// ---- changes ----

	protected string NumText(float f)
	{
		return DZS_PatchNum.Fixed6(f.ToString());
	}

	void MovePoint(DZS_Instance inst, DZS_PSpawnPoint p, float x, float z)
	{
		if (p.m_Kept)
			return;
		DZS_OpBuilder b = inst.BeginOperation(DZS_PSpawnsModel.OP, 1);
		if (p.m_Elem != "")
		{
			b.SetField(p.m_Elem, "x", NumText(x));
			b.SetField(p.m_Elem, "z", NumText(z));
		}
		else
		{
			map<string, string> f = new map<string, string>();
			f.Set("section", p.m_Section);
			f.Set("group", p.m_Group);
			f.Set("origin", "base");
			f.Set("bx", p.m_BX);
			f.Set("bz", p.m_BZ);
			f.Set("fx", p.m_BX);
			f.Set("fz", p.m_BZ);
			f.Set("x", NumText(x));
			f.Set("z", NumText(z));
			string id = b.Create(DZS_PSpawnsModel.POINT, DZS_PROJECT_ID, DZS_END, f);
			m_Sel = "e:" + id;
		}
		b.Commit("Spieler-Spawnpunkt verschieben", "Move player spawn point");
		DZS_Log.Info("pspawns: moved a point of " + p.GroupKey() + " to " + x + " " + z);
	}

	void RemoveSelected()
	{
		DZS_Instance inst = m_Kernel.GetShown();
		DZS_PSpawnPoint p = Selected();
		if (!inst || !p || p.m_Kept)
			return;
		DZS_OpBuilder b = inst.BeginOperation(DZS_PSpawnsModel.OP, 1);
		if (p.m_Own)
		{
			b.Delete(p.m_Elem);
			DZS_PSpawnGroup g = GroupOf(p.GroupKey());
			if (g && g.m_Elem != "" && PointsOf(p.GroupKey()) <= 1)
				b.Delete(g.m_Elem);
		}
		else if (p.m_Elem != "")
			b.SetField(p.m_Elem, "gone", "1");
		else
		{
			map<string, string> f = new map<string, string>();
			f.Set("section", p.m_Section);
			f.Set("group", p.m_Group);
			f.Set("origin", "base");
			f.Set("bx", p.m_BX);
			f.Set("bz", p.m_BZ);
			f.Set("x", p.m_BX);
			f.Set("z", p.m_BZ);
			f.Set("gone", "1");
			b.Create(DZS_PSpawnsModel.POINT, DZS_PROJECT_ID, DZS_END, f);
		}
		b.Commit("Spieler-Spawnpunkt entfernen", "Remove player spawn point");
		m_Sel = "";
		DZS_Log.Info("pspawns: removed a point of " + p.GroupKey());
	}

	// A whole group: an own group with its points, or a base group (its own points and point changes go with it).
	void RemoveGroup(string gk)
	{
		DZS_Instance inst = m_Kernel.GetShown();
		DZS_PSpawnGroup g = GroupOf(gk);
		if (!inst || !g || g.m_Kept || g.m_Name == "")
			return;
		DZS_OpBuilder b = inst.BeginOperation(DZS_PSpawnsModel.OP, 1);
		if (g.m_Elem != "")
			b.Delete(g.m_Elem);
		else
		{
			map<string, string> f = new map<string, string>();
			f.Set("section", g.m_Section);
			f.Set("name", g.m_Name);
			b.Create(DZS_PSpawnsModel.GONE, DZS_PROJECT_ID, DZS_END, f);
		}
		foreach (DZS_PSpawnPoint p : m_Points)
		{
			if (p.GroupKey() == gk && p.m_Elem != "" && !p.m_Kept)
				b.Delete(p.m_Elem);
		}
		b.Commit("Spawn-Gruppe entfernen", "Remove spawn group");
		m_Sel = "";
		m_SelGroup = "";
		DZS_Log.Info("pspawns: removed group " + gk);
	}

	// An own group's new name; false when the name is taken in its section or not allowed.
	bool RenameGroup(string gk, string name)
	{
		DZS_Instance inst = m_Kernel.GetShown();
		DZS_PSpawnGroup g = GroupOf(gk);
		if (!inst || !g || g.m_Elem == "")
			return false;
		if (name == g.m_Name)
			return true;
		bool bad = DZS_Names.Chars(name) > 64 || name.IndexOf("\"") >= 0 || name.IndexOf("<") >= 0 || name.IndexOf(">") >= 0 || name.IndexOf("&") >= 0 || name.IndexOf(":") >= 0;
		if (name == "" || bad || NameTaken(g.m_Section, name))
			return false;
		DZS_OpBuilder b = inst.BeginOperation(DZS_PSpawnsModel.OP, 1);
		b.SetField(g.m_Elem, "name", name);
		foreach (DZS_PSpawnPoint p : m_Points)
		{
			if (p.m_Own && !p.m_Kept && p.GroupKey() == gk)
				b.SetField(p.m_Elem, "group", name);
		}
		b.Commit("Spawn-Gruppe umbenennen", "Rename spawn group");
		string nk = g.m_Section + ":" + name;
		m_Open.Set(nk, IsOpen(gk));
		if (m_SelGroup == gk)
			m_SelGroup = nk;
		DZS_Log.Info("pspawns: renamed group " + gk + " to " + name);
		return true;
	}

	protected void PlaceAt(DZS_Instance inst, string key, vector pos)
	{
		if (key.IndexOf("new:") == 0)
		{
			NewGroup(inst, key.Substring(4, key.Length() - 4), pos[0], pos[2]);
			return;
		}
		if (key.IndexOf("g:") != 0)
			return;
		string gk = key.Substring(2, key.Length() - 2);
		int at = gk.IndexOf(":");
		if (at < 0)
			return;
		AddPoint(inst, gk.Substring(0, at), gk.Substring(at + 1, gk.Length() - at - 1), pos[0], pos[2]);
	}

	void AddPoint(DZS_Instance inst, string section, string group, float x, float z)
	{
		DZS_OpBuilder b = inst.BeginOperation(DZS_PSpawnsModel.OP, 1);
		map<string, string> f = new map<string, string>();
		f.Set("section", section);
		f.Set("group", group);
		f.Set("origin", "own");
		f.Set("x", NumText(x));
		f.Set("z", NumText(z));
		string id = b.Create(DZS_PSpawnsModel.POINT, DZS_PROJECT_ID, DZS_END, f);
		b.Commit("Spieler-Spawnpunkt hinzufügen", "Add player spawn point");
		Select("e:" + id);
		DZS_Log.Info("pspawns: added a point to " + section + ":" + group + " at " + x + " " + z);
	}

	// An own group of a section ("DzsSpawn", "DzsSpawn_2" …) with its first point.
	void NewGroup(DZS_Instance inst, string section, float x, float z)
	{
		string name = "DzsSpawn";
		int n = 2;
		while (NameTaken(section, name) || DZS_PSpawnsModel.OwnGroup(inst, section, name) != "")
		{
			name = "DzsSpawn_" + n;
			n++;
		}
		DZS_OpBuilder b = inst.BeginOperation(DZS_PSpawnsModel.OP, 1);
		map<string, string> gf = new map<string, string>();
		gf.Set("section", section);
		gf.Set("name", name);
		b.Create(DZS_PSpawnsModel.GROUP, DZS_PROJECT_ID, DZS_END, gf);
		map<string, string> pf = new map<string, string>();
		pf.Set("section", section);
		pf.Set("group", name);
		pf.Set("origin", "own");
		pf.Set("x", NumText(x));
		pf.Set("z", NumText(z));
		string pid = b.Create(DZS_PSpawnsModel.POINT, DZS_PROJECT_ID, DZS_END, pf);
		b.Commit("Spawn-Gruppe anlegen", "Add spawn group");
		Select("e:" + pid);
		m_Open.Set(section + ":" + name, true);
		DZS_Log.Info("pspawns: new group " + section + ":" + name + " at " + x + " " + z);
	}
}
