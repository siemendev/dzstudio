// Inspector of the Player spawns layer: the group of the selected point, or the group chosen in the list — its section,
// its points, the name of an own group, and removing the point or the whole group.
class DZS_PSpawnsPanel : DZS_PanelContent
{
	protected DZS_PSpawnsPlugin m_P;
	protected Widget m_Parent;
	protected Widget m_Root;
	protected int m_BuiltGen = -1;
	protected float m_Width;
	protected float m_H;
	protected float m_Y;
	protected ref array<ref DZS_Button> m_Buttons = new array<ref DZS_Button>();
	protected ref array<ref DZS_NumberField> m_Fields = new array<ref DZS_NumberField>();
	protected string m_GroupKey;

	void DZS_PSpawnsPanel(DZS_PSpawnsPlugin p)
	{
		m_P = p;
	}

	override void Build(Widget parent)
	{
		m_Parent = parent;
	}

	override float Layout(float width)
	{
		bool changed = Math.AbsFloat(width - m_Width) > 0.5;
		m_Width = width;
		Rebuild(changed);
		return m_H;
	}

	override void Update(float dt)
	{
		if (m_BuiltGen != m_P.m_Gen)
			Rebuild(false);
		foreach (DZS_NumberField f : m_Fields)
			f.Update(dt);
	}

	protected bool AnyFocused()
	{
		foreach (DZS_NumberField f : m_Fields)
		{
			if (f.IsFocused() || f.IsDragging())
				return true;
		}
		return false;
	}

	protected void Clear()
	{
		foreach (DZS_Button b : m_Buttons)
			b.Destroy();
		foreach (DZS_NumberField f : m_Fields)
			f.Destroy();
		m_Buttons.Clear();
		m_Fields.Clear();
		if (m_Root)
			m_Root.Unlink();
		m_Root = null;
	}

	protected float Pad() { return DZS_Scale.Px(12); }

	protected TextWidget Line(string text, string color, float size, float h)
	{
		TextWidget t = DZS_W.Text(m_Root, DZS_Font.READ, size, DZS_Color.Get(color));
		t.SetText(DZS_W.Literal(text));
		DZS_W.Place(t, Pad(), m_Y, m_Width - 2 * Pad(), DZS_Scale.Px(h));
		m_Y += DZS_Scale.Px(h);
		return t;
	}

	protected void Rebuild(bool force)
	{
		if (!m_Parent || m_Width <= 0)
			return;
		if (!force && m_BuiltGen == m_P.m_Gen)
			return;
		if (AnyFocused() && !force)
			return;
		m_BuiltGen = m_P.m_Gen;
		Clear();
		m_Root = DZS_W.Frame(m_Parent);
		m_Y = DZS_Scale.Px(8);
		DZS_PSpawnPoint p = m_P.Selected();
		if (p)
			GroupView(p.GroupKey(), p);
		else if (m_P.m_SelGroup != "")
			GroupView(m_P.m_SelGroup, null);
		else
			Summary();
		m_H = m_Y + DZS_Scale.Px(8);
		DZS_W.Place(m_Root, 0, 0, m_Width, m_H);
	}

	protected void Summary()
	{
		int pts = 0;
		int kept = 0;
		foreach (DZS_PSpawnPoint sp : m_P.m_Points)
		{
			if (!sp.m_Gone)
				pts++;
			if (sp.m_Kept)
				kept++;
		}
		Line(DZS_Texts.Pick("Spieler-Spawnpunkte", "Player spawn points"), "textMuted", 12, 18);
		Line(m_P.GroupsShown().ToString() + DZS_Texts.Pick(" Gruppen · ", " groups · ") + pts + DZS_Texts.Pick(" Punkte", " points"), "text", 14, 22);
		Line(DZS_Texts.Pick("Figur anklicken oder Gruppe in der Liste wählen.", "Click a figure or pick a group in the list."), "textQuiet", 13, 20);
		Line(DZS_Texts.Pick("Grün: eigene Punkte · Gelb: verschobene", "Green: own points · Yellow: moved"), "textQuiet", 13, 20);
		if (kept > 0)
			Line(DZS_Texts.Pick("Blau: außerhalb angelegt, nur sichtbar", "Blue: made outside, shown only"), "textQuiet", 13, 20);
		m_Y += DZS_Scale.Px(6);
		Line(DZS_Texts.Pick("Neuer Charakter: Spawn einer neuen Figur", "Fresh spawn: a new character spawns"), "textQuiet", 12, 18);
		Line(DZS_Texts.Pick("Serverwechsel: Spawn nach einem Serverwechsel", "Server hop: spawn after switching servers"), "textQuiet", 12, 18);
		Line(DZS_Texts.Pick("Reise: Spawn nach einer Reise zwischen Servern", "Travel: spawn after travelling between servers"), "textQuiet", 12, 18);
	}

	protected void GroupView(string gk, DZS_PSpawnPoint p)
	{
		DZS_PSpawnGroup g = m_P.GroupOf(gk);
		m_GroupKey = gk;
		if (!g)
			return;
		string kind = DZS_Texts.Pick("Gruppe der Basis", "Base group");
		if (g.m_Elem != "")
			kind = DZS_Texts.Pick("Eigene Gruppe", "Own group");
		else if (g.m_Name == "")
			kind = DZS_Texts.Pick("Punkte ohne Gruppe", "Points in no group");
		string sec = DZS_PSpawnsBase.SectionTitle(g.m_Section);
		Line(kind + " · " + sec, "textMuted", 12, 18);
		if (g.m_Elem != "" && !g.m_Kept)
			NameRow(g.m_Name);
		else
		{
			string title = g.m_Name;
			if (title == "")
				title = DZS_Texts.Pick("ohne Gruppe", "no group");
			Line(title, "text", 15, 24);
		}
		Line(DZS_PSpawnsPlugin.PointsText(m_P.PointsOf(gk)), "textQuiet", 13, 20);
		if (p)
		{
			m_Y += DZS_Scale.Px(6);
			string where = "x " + Math.Round(p.m_X) + " · z " + Math.Round(p.m_Z);
			if (p.m_Kept)
			{
				Line(where, "textQuiet", 13, 20);
				Line(DZS_KeptBlocks.ReadOnlyTitle(), "textMuted", 13, 20);
				Line(DZS_KeptBlocks.ReadOnlyHint(), "textQuiet", 13, 20);
				return;
			}
			if (p.m_Own)
				where += DZS_Texts.Pick(" · eigener Punkt", " · own point");
			else if (p.m_Moved)
				where += DZS_Texts.Pick(" · verschoben", " · moved");
			Line(where, "textQuiet", 13, 20);
			int here = m_P.StackSize(p);
			if (here > 1)
			{
				string hereText = m_P.HereText(here);
				string next = DZS_Texts.Pick(" · Klick auf die Figur wechselt", " · click the figure for the next");
				Line(hereText + next, "textQuiet", 13, 20);
			}
		}
		if (g.m_Kept)
		{
			Line(DZS_KeptBlocks.ReadOnlyTitle(), "textMuted", 13, 20);
			return;
		}
		m_Y += DZS_Scale.Px(8);
		DZS_Button add = new DZS_Button(m_Root, "ghost", DZS_Texts.Pick("Punkt hinzufügen", "Add point"), "plus");
		add.Place(Pad(), m_Y);
		add.m_OnClick.Insert(OnAdd);
		m_Buttons.Insert(add);
		m_Y += DZS_Scale.Px(32);
		if (p)
		{
			DZS_Button rem = new DZS_Button(m_Root, "danger", DZS_Texts.Pick("Punkt entfernen", "Remove point"), "trash");
			rem.Place(Pad(), m_Y);
			rem.m_OnClick.Insert(OnRemove);
			m_Buttons.Insert(rem);
			m_Y += DZS_Scale.Px(32);
		}
		if (g.m_Name != "")
		{
			DZS_Button remG = new DZS_Button(m_Root, "danger", DZS_Texts.Pick("Gruppe entfernen", "Remove group"), "trash");
			remG.Place(Pad(), m_Y);
			remG.m_OnClick.Insert(OnRemoveGroup);
			m_Buttons.Insert(remG);
			m_Y += DZS_Scale.Px(32);
		}
	}

	protected void NameRow(string name)
	{
		float rowH = DZS_Scale.Px(26);
		TextWidget l = DZS_W.Text(m_Root, DZS_Font.READ, 13, DZS_Color.Get("textMuted"));
		l.SetText(DZS_Texts.Pick("Name", "Name"));
		DZS_W.Place(l, Pad(), m_Y, m_Width * 0.3, rowH);
		DZS_TextField f = new DZS_TextField("pspawns.name", "", "textMuted", 180);
		f.Build(m_Root);
		f.ShowValue(name);
		f.m_OnCommit.Insert(OnName);
		f.Place(m_Width - Pad() - f.GetWidth(), m_Y, rowH);
		m_Fields.Insert(f);
		m_Y += rowH + DZS_Scale.Px(4);
	}

	void OnName(DZS_NumberField f, string typed, DZS_FieldResult r)
	{
		string t = typed;
		t.TrimInPlace();
		r.m_Ok = t == "" || m_P.RenameGroup(m_GroupKey, t);
	}

	void OnAdd(DZS_Button b)
	{
		m_P.Arm("g:" + m_GroupKey, false);
	}

	void OnRemove(DZS_Button b)
	{
		m_P.RemoveSelected();
	}

	void OnRemoveGroup(DZS_Button b)
	{
		m_P.RemoveGroup(m_GroupKey);
	}
}
