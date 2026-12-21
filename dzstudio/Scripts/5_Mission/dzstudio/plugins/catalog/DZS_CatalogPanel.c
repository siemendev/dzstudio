// Search field of the catalog: a click empties it for typing and
// keeps the text before as placeholder (and as the search) until something is typed; Ctrl+F keeps the text;
// Esc brings the text before back; "×" and a right click empty it for good.
class DZS_CatSearchField : DZS_SearchField
{
	string m_Before;
	bool m_KeepOnFocus;
	bool m_Committed;
	protected string m_PlaceholderText;

	void SetPlaceholderText(string p)
	{
		m_PlaceholderText = p;
	}

	// What the search uses now.
	string Query()
	{
		string t = m_Edit.GetText();
		if (m_Focused && t == "")
			return m_Before;
		return t;
	}

	override void OnFocusChanged(bool focused)
	{
		if (focused)
		{
			m_Committed = false;
			m_Before = m_Edit.GetText();
			if (!m_KeepOnFocus)
				m_Edit.SetText("");
			m_KeepOnFocus = false;
		}
		else if (!m_Committed || m_Edit.GetText() == "")
			m_Edit.SetText(m_Before);
		m_Focused = focused;
		UpdateBorder();
		RefreshExtras();
	}

	override void RefreshExtras()
	{
		string t = m_Edit.GetText();
		string ph = m_PlaceholderText;
		if (m_Focused && t == "" && m_Before != "")
			ph = m_Before;
		m_Placeholder.SetText(DZS_W.Literal(ph));
		m_Placeholder.Show(t == "");
		m_Clear.Show(t != "" || (m_Focused && m_Before != ""));
	}

	override void OnClear(DZS_Button b)
	{
		m_Before = "";
		m_Committed = true;
		if (m_Focused)
			DZS_Kernel.Get().GetScreen().Unfocus(false);
		SetText("");
	}
}

// Empty state: symbol in the octagon frame, title in the display font, one sentence, buttons.
class DZS_CatEmpty : Managed
{
	Widget m_Root;
	protected ImageWidget m_Frame;
	protected ImageWidget m_Icon;
	protected ref array<Widget> m_Blocks;
	protected TextWidget m_Title;
	protected ref array<TextWidget> m_Lines;
	ref DZS_Button m_B1;
	ref DZS_Button m_B2;
	protected string m_Text;
	protected bool m_Loading;
	protected float m_T;

	void DZS_CatEmpty(Widget parent)
	{
		m_Root = DZS_W.Frame(parent);
		m_Frame = DZS_W.Icon(m_Root, "octagon", DZS_Color.Get("lineStrong"));
		m_Icon = DZS_W.Icon(m_Root, "search", DZS_Color.Get("textMuted"));
		m_Blocks = new array<Widget>();
		for (int i = 0; i < 4; i++)
			m_Blocks.Insert(DZS_W.Panel(m_Root, DZS_Color.Get("blockEmpty")));
		m_Title = DZS_W.Text(m_Root, DZS_Font.DISPLAY, 24, DZS_Color.Get("text"), true);
		m_Lines = new array<TextWidget>();
		m_B1 = new DZS_Button(m_Root, "side", "");
		m_B2 = new DZS_Button(m_Root, "side", "");
	}

	void Set(string icon, string title, string text, string b1, string b2, bool loading)
	{
		DZS_W.SetIcon(m_Icon, icon);
		m_Title.SetText(DZS_W.Literal(title));
		m_Text = text;
		m_Loading = loading;
		m_B1.SetLabel(b1);
		m_B2.SetLabel(b2);
		m_B1.Show(b1 != "");
		m_B2.Show(b2 != "");
	}

	void Show(bool s) { m_Root.Show(s); }

	float Place(float x, float y, float w)
	{
		DZS_W.Place(m_Root, x, y, w, DZS_Scale.Px(400));
		float cy = DZS_Scale.Px(24);
		float box = DZS_Scale.Px(56);
		float bx = (w - box) / 2;
		DZS_W.Place(m_Frame, bx, cy, box, box);
		float ic = DZS_Scale.Px(24);
		DZS_W.Place(m_Icon, bx + (box - ic) / 2, cy + (box - ic) / 2, ic, ic);
		m_Frame.Show(!m_Loading);
		m_Icon.Show(!m_Loading);
		float bs = DZS_Scale.Px(10);
		for (int i = 0; i < m_Blocks.Count(); i++)
		{
			m_Blocks[i].Show(m_Loading);
			DZS_W.Place(m_Blocks[i], (w - 4 * bs - 3 * DZS_Scale.Px(4)) / 2 + i * (bs + DZS_Scale.Px(4)), cy + (box - bs) / 2, bs, bs);
		}
		cy += box + DZS_Scale.Px(12);
		DZS_W.Place(m_Title, 0, cy, w, DZS_Scale.Px(30));
		cy += DZS_Scale.Px(34);
		array<string> lines = DZS_CatEmpty.Wrap(m_Root, m_Text, w - DZS_Scale.Px(24));
		while (m_Lines.Count() < lines.Count())
			m_Lines.Insert(DZS_W.Text(m_Root, DZS_Font.READ, 13, DZS_Color.Get("textMuted"), true));
		for (int k = 0; k < m_Lines.Count(); k++)
		{
			m_Lines[k].Show(k < lines.Count());
			if (k >= lines.Count())
				continue;
			m_Lines[k].SetText(DZS_W.Literal(lines[k]));
			DZS_W.Place(m_Lines[k], 0, cy, w, DZS_Scale.Px(18));
			cy += DZS_Scale.Px(18);
		}
		cy += DZS_Scale.Px(12);
		if (m_B1.GetWidget().IsVisible())
		{
			m_B1.Place((w - m_B1.GetWidth()) / 2, cy);
			cy += m_B1.GetHeight() + DZS_Scale.Px(6);
		}
		if (m_B2.GetWidget().IsVisible())
		{
			m_B2.Place((w - m_B2.GetWidth()) / 2, cy);
			cy += m_B2.GetHeight() + DZS_Scale.Px(6);
		}
		return cy;
	}

	void Update(float dt)
	{
		if (!m_Loading)
			return;
		m_T += dt;
		int lit = Math.Floor(m_T / 0.2);
		lit = lit % 4;
		for (int i = 0; i < m_Blocks.Count(); i++)
		{
			if (i == lit)
				m_Blocks[i].SetColor(DZS_Color.Get("accent"));
			else
				m_Blocks[i].SetColor(DZS_Color.Get("blockEmpty"));
		}
	}

	protected static TextWidget s_Probe;

	// Lines of a text no wider than w in the reading font (the game's text widgets do not wrap here).
	static array<string> Wrap(Widget parent, string text, float w)
	{
		array<string> r = new array<string>();
		if (!s_Probe)
		{
			s_Probe = DZS_W.Text(parent, DZS_Font.READ, 13, 0);
			s_Probe.Show(false);
		}
		array<string> words = new array<string>();
		text.Split(" ", words);
		string cur = "";
		foreach (string word : words)
		{
			string tryLine = word;
			if (cur != "")
				tryLine = cur + " " + word;
			s_Probe.SetText(DZS_W.Literal(tryLine));
			if (DZS_W.TextWidth(s_Probe) > w && cur != "")
			{
				r.Insert(cur);
				cur = word;
			}
			else
				cur = tryLine;
		}
		if (cur != "")
			r.Insert(cur);
		return r;
	}
}

// Pictures on their way: "LOADING PICTURES 12 / 30" over a thin bar, a running segment while there is no
// count yet; when the last one is in, the full bar stays a moment.
class DZS_CatPhotoBar : Managed
{
	static const float HOLD = 0.8;

	protected Widget m_Root;
	protected TextWidget m_Label;
	protected TextWidget m_Count;
	protected Widget m_Track;
	protected Widget m_TrackBg;
	protected Widget m_Fill;
	protected bool m_Busy;
	protected bool m_Known;
	protected float m_Share;
	protected float m_Shown;
	protected float m_Hold;
	protected float m_T;
	protected string m_CountText;

	void DZS_CatPhotoBar(Widget parent)
	{
		m_Root = DZS_W.Frame(parent);
		m_Label = DZS_W.Text(m_Root, DZS_Font.LABEL, 10, DZS_Color.Get("textMuted"));
		m_Count = DZS_W.Text(m_Root, DZS_Font.LABEL, 10, DZS_Color.Get("textMuted"), false, true);
		m_Track = DZS_W.Frame(m_Root);
		m_Track.SetFlags(WidgetFlags.CLIPCHILDREN);
		m_TrackBg = DZS_W.Panel(m_Track, DZS_Color.Get("blockEmpty"));
		m_Fill = DZS_W.Panel(m_Track, DZS_Color.Get("accent"));
		m_Root.Show(false);
	}

	// Takes the state of the catalog's image sources; true while the bar is to be shown.
	bool Update(DZS_CatalogPlugin p, float dt)
	{
		int done, total;
		bool busy = p.PhotoProgress(done, total);
		m_T += dt;
		if (busy)
		{
			m_Busy = true;
			m_Known = total > 0;
			m_Hold = HOLD;
			if (m_Known)
			{
				m_Share = done;
				m_Share = m_Share / total;
				string sd = done.ToString();
				string st = total.ToString();
				m_CountText = DZS_Texts.Fmt("catalog.photos.count", sd, st);
			}
		}
		else if (m_Busy)
		{
			m_Busy = false;
			m_Share = 1;
			m_CountText = "";
		}
		if (!m_Busy)
		{
			m_Hold -= dt;
			if (m_Hold <= 0)
			{
				m_Shown = 0;
				m_Root.Show(false);
				return false;
			}
		}
		if (m_Shown > m_Share)
			m_Shown = m_Share;
		m_Shown += (m_Share - m_Shown) * Math.Min(1, dt * 10);
		string label = "catalog.photos.loading";
		if (!m_Known)
			label = "catalog.photos.list";
		if (!m_Busy)
			label = "catalog.photos.done";
		m_Label.SetText(DZS_Texts.Upper(DZS_Texts.Get(label)));
		m_Count.SetText(m_CountText);
		m_Root.Show(true);
		return true;
	}

	float Height() { return DZS_Scale.Px(30); }

	void Place(float x, float y, float w)
	{
		float h = Height();
		DZS_W.Place(m_Root, x, y, w, h);
		float lh = DZS_Scale.Px(16);
		DZS_W.Place(m_Label, 0, DZS_Scale.Px(4), w * 0.7, lh);
		DZS_W.Place(m_Count, w * 0.4, DZS_Scale.Px(4), w * 0.6, lh);
		float th = DZS_Scale.Px(3);
		float ty = DZS_Scale.Px(4) + lh + DZS_Scale.Px(4);
		DZS_W.Place(m_Track, 0, ty, w, th);
		DZS_W.Place(m_TrackBg, 0, 0, w, th);
		if (m_Busy && !m_Known)
		{
			float seg = w * 0.25;
			float run = m_T * 0.8;
			run = run - Math.Floor(run);
			DZS_W.Place(m_Fill, -seg + run * (w + seg), 0, seg, th);
		}
		else
			DZS_W.Place(m_Fill, 0, 0, w * m_Shown, th);
	}
}


// The group chips of the bar roll with the wheel when they are taller than the room they may take.
class DZS_CatChipWheel : DZS_HitListener
{
	DZS_CatalogPanel m_Panel;

	override bool OnHitWheel(DZS_Hit h, int delta)
	{
		return m_Panel.ChipWheel(delta);
	}
}

class DZS_CatPanelTiles : DZS_CatTileOwner
{
	DZS_CatalogPanel m_Panel;

	override void OnTileClick(DZS_CatTile t, int button) { m_Panel.m_P.OnTileClick(t, button, "bar"); }
	override void OnTileStar(DZS_CatTile t) { m_Panel.m_P.ToggleFavourite(t.m_Entry); }
	override void OnTileDrag(DZS_CatTile t) { m_Panel.m_P.OnTileDrag(t); }
}

// Heading of one group in the list: name left, count right, on an opaque strip so it can stand over the rows.
class DZS_CatSection : Managed
{
	protected Widget m_Bg;
	protected TextWidget m_Name;
	protected TextWidget m_Count;
	protected string m_Label;
	protected float m_FitW = -1;

	void DZS_CatSection(Widget parent)
	{
		m_Bg = DZS_W.Panel(parent, DZS_Color.Get("surfaceRaised"));
		m_Name = DZS_W.Text(m_Bg, DZS_Font.LABEL, 10, DZS_Color.Get("textMuted"));
		m_Count = DZS_W.Text(m_Bg, DZS_Font.MONO, 10, DZS_Color.Get("textQuiet"), false, true);
	}

	void Place(float y, float w, float h, string name, int count)
	{
		if (name == "")
			name = DZS_Texts.Get("catalog.group.more");
		DZS_W.Place(m_Bg, 0, y, w, h);
		float pad = DZS_Scale.Px(12);
		float nameW = w - 2 * pad - DZS_Scale.Px(40);
		if (name != m_Label || nameW != m_FitW)
		{
			m_Label = name;
			m_FitW = nameW;
			DZS_W.FitText(m_Name, DZS_Texts.Upper(name), nameW);
		}
		DZS_W.Place(m_Name, pad, 0, nameW, h);
		m_Count.SetText(count.ToString());
		DZS_W.Place(m_Count, w - pad - DZS_Scale.Px(40), 0, DZS_Scale.Px(40), h);
	}

	void Show(bool s) { m_Bg.Show(s); }
}

// Catalog bar: search, recent row, every category as an icon cell (fixed, never scrolls), the chosen category's name
// and its groups as chips, the list with one heading per group (only visible rows are built; the heading of the
// group at the top stays put), foot with "All objects in full screen". A chip rolls the list to its group; the chip
// of the group at the top is lit.
class DZS_CatalogPanel : DZS_PanelContent
{
	DZS_CatalogPlugin m_P;
	protected Widget m_Root;
	ref DZS_CatSearchField m_Search;
	protected ref DZS_CatPanelTiles m_TileOwner;
	protected ref array<ref DZS_CatTile> m_Recent;
	protected TextWidget m_RecentEmpty;
	protected ref array<ref DZS_Button> m_CatCells;
	protected ref array<string> m_CatTips;
	protected TextWidget m_CatName;
	protected TextWidget m_CatCount;
	protected ref DZS_CatChipWheel m_ChipWheel;
	protected ref DZS_Hit m_ChipClip;
	protected Widget m_ChipBar;
	protected ref array<ref DZS_Button> m_Chips;
	protected string m_ChipsFor = "-";
	protected float m_ChipScroll;
	protected float m_ChipContentH;
	protected float m_ChipViewH;
	protected string m_ChipLit;
	protected Widget m_ListLine;
	protected Widget m_ListClip;
	protected ref DZS_Hit m_ListHit;
	protected ref array<ref DZS_CatTile> m_Rows;
	protected ref array<ref DZS_CatSection> m_Sections;
	protected ref DZS_CatSection m_Sticky;
	protected Widget m_ScrollBar;
	protected ref DZS_CatEmpty m_Empty;
	protected ref DZS_CatPhotoBar m_PhotoBar;
	protected Widget m_FootLine;
	protected ref DZS_Button m_FullButton;
	// the list as slots: a row (entry index) or a heading (-1), with its top in reference pixels
	protected ref array<int> m_SlotEntry;
	protected ref array<float> m_SlotTop;
	protected ref array<string> m_SlotGroup;
	protected ref array<float> m_EntryTop;
	protected ref map<string, float> m_GroupTop;
	protected ref map<string, int> m_GroupCount;
	protected float m_ContentRef;
	protected array<DZS_CatEntry> m_SlotsFor;
	protected string m_SlotsCat = "-";
	protected int m_SlotsRev = -1;
	protected bool m_Sectioned;
	protected string m_ScrollToGroup;
	protected float m_W;
	protected float m_H;
	protected float m_ListY;
	protected float m_ListH;
	float m_Scroll;
	protected bool m_Built;
	static const float ROW_H = 48;
	static const float SECTION_H = 24;
	static const float CELL_H = 32;
	static const float CELL_MIN_W = 34;
	static const float CELL_GAP = 3;
	static const float CHIP_H = 22;
	static const float CHIP_GAP = 4;
	// share of the bar the chips may take; Items has 31 groups, more than that rolls inside the chips
	static const float CHIP_SHARE = 0.2;

	void DZS_CatalogPanel(DZS_CatalogPlugin p)
	{
		m_P = p;
	}

	override bool FillsView() { return true; }

	override void Build(Widget parent)
	{
		m_Root = DZS_W.Frame(parent);
		m_TileOwner = new DZS_CatPanelTiles();
		m_TileOwner.m_Panel = this;
		m_Search = new DZS_CatSearchField("catalog.search", DZS_Texts.Get("catalog.search.placeholder"));
		m_Search.Build(m_Root);
		m_Search.SetPlaceholderText(DZS_Texts.Get("catalog.search.placeholder"));
		m_Search.m_OnCommit.Insert(OnSearchCommit);
		m_Recent = new array<ref DZS_CatTile>();
		for (int i = 0; i < 8; i++)
			m_Recent.Insert(new DZS_CatTile(m_Root, "small", m_TileOwner));
		m_RecentEmpty = DZS_W.Text(m_Root, DZS_Font.READ, 12, DZS_Color.Get("textQuiet"));
		m_RecentEmpty.SetText(DZS_Texts.Get("catalog.recent.empty"));
		m_CatCells = new array<ref DZS_Button>();
		m_CatTips = new array<string>();
		m_CatName = DZS_W.Text(m_Root, DZS_Font.READ, 13, DZS_Color.Get("text"));
		m_CatCount = DZS_W.Text(m_Root, DZS_Font.MONO, 11, DZS_Color.Get("textQuiet"), false, true);
		m_ChipWheel = new DZS_CatChipWheel();
		m_ChipWheel.m_Panel = this;
		m_ChipClip = new DZS_Hit(m_Root, m_ChipWheel, "catalog.chips");
		m_ChipClip.m_Surface = true;
		m_ChipClip.m_W.SetFlags(WidgetFlags.CLIPCHILDREN);
		m_ChipBar = DZS_W.Panel(m_ChipClip.m_W, DZS_Color.Get("lineStrong"));
		m_Chips = new array<ref DZS_Button>();
		m_ListLine = DZS_W.Panel(m_Root, DZS_Color.Get("line"));
		m_ListHit = new DZS_Hit(m_Root, null, "catalog.list");
		m_ListHit.m_Surface = true;
		m_ListClip = m_ListHit.m_W;
		m_ListClip.SetFlags(WidgetFlags.CLIPCHILDREN);
		m_Rows = new array<ref DZS_CatTile>();
		m_Sections = new array<ref DZS_CatSection>();
		// in the bar, not in the list, so it stands over rows the list builds later
		m_Sticky = new DZS_CatSection(m_Root);
		m_ScrollBar = DZS_W.Panel(m_Root, DZS_Color.Get("lineStrong"));
		m_Empty = new DZS_CatEmpty(m_ListClip);
		m_Empty.m_B1.m_OnClick.Insert(OnEmptyButton1);
		m_Empty.m_B2.m_OnClick.Insert(OnEmptyButton2);
		m_PhotoBar = new DZS_CatPhotoBar(m_Root);
		m_FootLine = DZS_W.Panel(m_Root, DZS_Color.Get("line"));
		m_FullButton = new DZS_Button(m_Root, "side", DZS_Texts.Get("catalog.full.open"), "maximize-2");
		m_FullButton.m_OnClick.Insert(OnFullClick);
		m_SlotEntry = new array<int>();
		m_SlotTop = new array<float>();
		m_SlotGroup = new array<string>();
		m_EntryTop = new array<float>();
		m_GroupTop = new map<string, float>();
		m_GroupCount = new map<string, int>();
		m_Built = true;
	}

	void OnSearchCommit(DZS_NumberField f, string typed, DZS_FieldResult r)
	{
		m_Search.m_Committed = true;
		r.m_Ok = true;
	}

	void OnFullClick(DZS_Button b)
	{
		m_P.OpenFull();
	}

	void OnEmptyButton1(DZS_Button b)
	{
		m_P.ClearSearch();
	}

	void OnEmptyButton2(DZS_Button b)
	{
		m_P.SetCategory("all");
	}

	void OnCatCell(DZS_Button b)
	{
		m_P.SetCategory(b.m_Tag);
	}

	// A chip rolls the list to its group; a group chosen elsewhere (full screen, test command) gives way to the whole
	// category first.
	void OnChip(DZS_Button b)
	{
		m_ScrollToGroup = b.m_Tag;
		if (m_P.m_Group != "")
			m_P.SetGroup("");
		DZS_Log.Info("catalog: chip " + m_P.m_Cat + "/" + b.m_Tag);
	}

	bool ChipWheel(int delta)
	{
		if (m_ChipContentH <= m_ChipViewH)
			return false;
		m_ChipScroll = Math.Clamp(m_ChipScroll - delta * DZS_Scale.Px(CHIP_H + CHIP_GAP), 0, m_ChipContentH - m_ChipViewH);
		return true;
	}

	// One icon cell per category; returns the height they take.
	protected float LayoutCells(float x, float y, float w)
	{
		array<string> keys = m_P.RowKeys();
		while (m_CatCells.Count() < keys.Count())
		{
			DZS_Button b = new DZS_Button(m_Root, "ghost", "", "shapes", CELL_H);
			b.m_OnClick.Insert(OnCatCell);
			m_CatCells.Insert(b);
			m_CatTips.Insert("");
		}
		float f = DZS_Scale.Factor();
		float wRef = w / f;
		int cols = Math.Max(1, Math.Floor((wRef + CELL_GAP) / (CELL_MIN_W + CELL_GAP)));
		float cellRef = (wRef - (cols - 1) * CELL_GAP) / cols;
		float cells = keys.Count();
		int rows = Math.Ceil(cells / cols);
		for (int i = 0; i < m_CatCells.Count(); i++)
		{
			DZS_Button c = m_CatCells[i];
			bool shown = i < keys.Count();
			c.Show(shown);
			if (!shown)
				continue;
			string key = keys[i];
			if (c.m_Tag != key)
			{
				c.m_Tag = key;
				c.SetIcon(CellIcon(key));
			}
			int n = m_P.Count(key);
			string tip = m_P.CategoryName(key) + " · " + n.ToString();
			if (tip != m_CatTips[i])
			{
				m_CatTips[i] = tip;
				c.SetTip(tip);
			}
			bool on = key == m_P.m_Cat;
			c.SetOn(on);
			c.SetEnabled(on || n > 0);
			c.SetFixedWidth(cellRef);
			int col = i % cols;
			int row = i / cols;
			c.Place(x + DZS_Scale.Px(col * (cellRef + CELL_GAP)), y + DZS_Scale.Px(row * (CELL_H + CELL_GAP)));
		}
		return DZS_Scale.Px(rows * CELL_H + (rows - 1) * CELL_GAP);
	}

	protected string CellIcon(string key)
	{
		if (key == "all")
			return "library";
		if (key == "favorites")
			return "star";
		return DZS_CatalogPlugin.CategoryIcon(key);
	}

	protected void RebuildChips()
	{
		foreach (DZS_Button old : m_Chips)
			old.m_Hit.Destroy();
		m_Chips.Clear();
		m_ChipScroll = 0;
		m_ChipLit = "";
		if (!m_Sectioned)
			return;
		array<DZS_CatGroup> groups = m_P.m_Store.GroupsOf(m_P.m_Cat);
		foreach (DZS_CatGroup g : groups)
		{
			DZS_Button b = new DZS_Button(m_ChipClip.m_W, "chip", g.m_Name, "", CHIP_H);
			b.m_Tag = g.m_Key;
			b.m_OnClick.Insert(OnChip);
			m_Chips.Insert(b);
		}
	}

	// The chips wrap into lines; returns the height they take.
	protected float LayoutChips(float x, float y, float w)
	{
		string want = m_P.m_Cat + "/" + m_SlotsRev.ToString();
		if (m_Sectioned)
			want += "/sections";
		if (want != m_ChipsFor)
		{
			m_ChipsFor = want;
			RebuildChips();
		}
		bool any = m_Chips.Count() > 0;
		m_ChipClip.m_W.Show(any);
		if (!any)
			return 0;
		float ch = DZS_Scale.Px(CHIP_H);
		float gap = DZS_Scale.Px(CHIP_GAP);
		float cx = 0;
		float cy = 0;
		string lit = TopGroup();
		float litTop = 0;
		foreach (DZS_Button b : m_Chips)
		{
			string label = m_P.m_Store.GroupNameOf(m_P.m_Cat, b.m_Tag) + " " + m_GroupCount.Get(b.m_Tag).ToString();
			if (label != b.GetLabel())
				b.SetLabel(label);
			float bw = Math.Min(b.GetWidth(), w);
			if (cx > 0 && cx + bw > w)
			{
				cx = 0;
				cy += ch + gap;
			}
			b.SetOn(b.m_Tag == lit);
			b.SetEnabled(m_GroupCount.Get(b.m_Tag) > 0);
			if (b.m_Tag == lit)
				litTop = cy;
			b.Place(cx, cy - m_ChipScroll);
			cx += bw + gap;
		}
		m_ChipContentH = cy + ch;
		m_ChipViewH = Math.Min(m_ChipContentH, Math.Max(m_H * CHIP_SHARE, 2 * ch + gap));
		if (lit != m_ChipLit)
		{
			m_ChipLit = lit;
			if (litTop < m_ChipScroll)
				m_ChipScroll = litTop;
			if (litTop + ch > m_ChipScroll + m_ChipViewH)
				m_ChipScroll = litTop + ch - m_ChipViewH;
		}
		m_ChipScroll = Math.Clamp(m_ChipScroll, 0, m_ChipContentH - m_ChipViewH);
		m_ChipClip.Place(x, y, w, m_ChipViewH);
		bool more = m_ChipContentH > m_ChipViewH;
		m_ChipBar.Show(more);
		if (more)
		{
			float bh = Math.Max(DZS_Scale.Px(12), m_ChipViewH * m_ChipViewH / m_ChipContentH);
			float by = (m_ChipViewH - bh) * m_ChipScroll / (m_ChipContentH - m_ChipViewH);
			DZS_W.Place(m_ChipBar, w - DZS_Scale.Px(3), by, DZS_Scale.Px(3), bh);
		}
		return m_ChipViewH;
	}

	// The list's slots: in a category with groups a heading before each group (the plugin keeps the list in
	// group order), else only rows.
	protected void RebuildSlots()
	{
		array<DZS_CatEntry> items = m_P.ListItems();
		m_SlotsFor = items;
		m_SlotsCat = m_P.m_Cat;
		m_SlotsRev = m_P.m_Store.m_GroupRev;
		m_Sectioned = !m_P.InLayer() && m_P.HasGroups(m_P.m_Cat);
		m_SlotEntry.Clear();
		m_SlotTop.Clear();
		m_SlotGroup.Clear();
		m_EntryTop.Clear();
		m_GroupTop.Clear();
		m_GroupCount.Clear();
		float top = 0;
		string current = "-";
		for (int i = 0; i < items.Count(); i++)
		{
			DZS_CatEntry e = items[i];
			if (m_Sectioned)
			{
				m_GroupCount.Set(e.m_Group, m_GroupCount.Get(e.m_Group) + 1);
				if (e.m_Group != current)
				{
					current = e.m_Group;
					m_SlotEntry.Insert(-1);
					m_SlotTop.Insert(top);
					m_SlotGroup.Insert(current);
					m_GroupTop.Set(current, top);
					top += SECTION_H;
				}
			}
			m_SlotEntry.Insert(i);
			m_SlotTop.Insert(top);
			m_SlotGroup.Insert(current);
			m_EntryTop.Insert(top);
			top += ROW_H;
		}
		m_ContentRef = top;
	}

	protected bool SlotsStale()
	{
		return m_SlotsFor != m_P.ListItems() || m_SlotsCat != m_P.m_Cat || m_SlotsRev != m_P.m_Store.m_GroupRev;
	}

	// Group of the heading at the top of the list (the one that stays put).
	protected string TopGroup()
	{
		if (!m_Sectioned || m_SlotTop.Count() == 0)
			return "";
		int i = FirstSlot(m_Scroll / DZS_Scale.Factor() + 1);
		return m_SlotGroup[i];
	}

	// Last slot whose top is at or above this reference y.
	protected int FirstSlot(float yRef)
	{
		int lo = 0;
		int hi = m_SlotTop.Count() - 1;
		while (lo < hi)
		{
			int mid = (lo + hi + 1) / 2;
			if (m_SlotTop[mid] <= yRef)
				lo = mid;
			else
				hi = mid - 1;
		}
		return lo;
	}

	override void SetView(float width, float height)
	{
		m_W = width;
		m_H = height;
	}

	override bool Wheel(int delta)
	{
		m_Scroll -= delta * DZS_Scale.Px(ROW_H) * 3;
		ClampScroll();
		return true;
	}

	protected void ClampScroll()
	{
		float total = m_ContentRef * DZS_Scale.Factor();
		m_Scroll = Math.Clamp(m_Scroll, 0, Math.Max(0, total - m_ListH));
	}

	// Rolls the list so that this index is in view, below the heading that stays at the top.
	void ScrollToIndex(int i)
	{
		if (SlotsStale())
			RebuildSlots();
		if (i < 0 || i >= m_EntryTop.Count())
			return;
		float f = DZS_Scale.Factor();
		float top = m_EntryTop[i] * f;
		float rowH = DZS_Scale.Px(ROW_H);
		float head = 0;
		if (m_Sectioned)
			head = DZS_Scale.Px(SECTION_H);
		if (top - head < m_Scroll)
			m_Scroll = top - head;
		else if (top + rowH > m_Scroll + m_ListH)
			m_Scroll = top + rowH - m_ListH;
		ClampScroll();
	}

	void ResetScroll()
	{
		m_Scroll = 0;
	}

	override void Update(float dt)
	{
		if (!m_Built || m_W <= 0)
			return;
		if (SlotsStale())
			RebuildSlots();
		if (m_ScrollToGroup != "" && m_P.m_Group == "")
		{
			if (m_GroupTop.Contains(m_ScrollToGroup))
				m_Scroll = m_GroupTop.Get(m_ScrollToGroup) * DZS_Scale.Factor();
			m_ScrollToGroup = "";
		}
		float pad = DZS_Scale.Px(12);
		float y = DZS_Scale.Px(10);
		DZS_W.Place(m_Root, 0, 0, m_W, m_H);
		m_Search.SetWidth((m_W - 2 * pad) / DZS_Scale.Factor());
		m_Search.Place(pad, y, DZS_Scale.Px(32));
		m_Search.RefreshExtras();
		y += DZS_Scale.Px(32) + DZS_Scale.Px(10);
		// in a layer: no recent row, no categories, no full screen — only what the layer creates
		bool layer = m_P.InLayer();
		// recent row
		array<DZS_CatEntry> recent = m_P.RecentEntries(8);
		if (layer)
			recent.Clear();
		float rs = DZS_Scale.Px(32);
		float rg = DZS_Scale.Px(4);
		for (int i = 0; i < m_Recent.Count(); i++)
		{
			DZS_CatTile t = m_Recent[i];
			bool on = i < recent.Count();
			t.Show(on);
			if (!on)
				continue;
			t.Bind(recent[i]);
			t.m_InHand = m_P.IsInHand(recent[i]);
			t.Place(pad + i * (rs + rg), y, rs);
			t.Refresh("", dt);
		}
		m_RecentEmpty.Show(recent.Count() == 0 && !layer);
		DZS_W.Place(m_RecentEmpty, pad, y, m_W - 2 * pad, rs);
		if (!layer)
			y += rs + DZS_Scale.Px(10);
		foreach (DZS_Button cell : m_CatCells)
			cell.Show(!layer);
		m_CatName.Show(!layer);
		m_CatCount.Show(!layer);
		if (layer)
			m_ChipClip.m_W.Show(false);
		else
		{
			y += LayoutCells(pad, y, m_W - 2 * pad) + DZS_Scale.Px(10);
			float th = DZS_Scale.Px(20);
			DZS_W.Place(m_CatName, pad, y, m_W - 2 * pad - DZS_Scale.Px(56), th);
			m_CatName.SetText(m_P.CategoryName(m_P.m_Cat));
			m_CatCount.SetText(m_P.ListCount().ToString());
			DZS_W.Place(m_CatCount, m_W - pad - DZS_Scale.Px(56), y, DZS_Scale.Px(56), th);
			y += th + DZS_Scale.Px(6);
			float chips = LayoutChips(pad, y, m_W - 2 * pad);
			if (chips > 0)
				y += chips + DZS_Scale.Px(8);
		}
		DZS_W.Place(m_ListLine, 0, y, m_W, 1);
		y += 1;
		float footH = DZS_Scale.Px(48);
		if (layer)
			footH = 0;
		m_FootLine.Show(!layer);
		m_FullButton.Show(!layer);
		float barH = 0;
		if (m_PhotoBar.Update(m_P, dt))
		{
			barH = m_PhotoBar.Height() + DZS_Scale.Px(4);
			m_PhotoBar.Place(pad, m_H - footH - barH, m_W - 2 * pad);
		}
		m_ListY = y;
		m_ListH = Math.Max(0, m_H - y - footH - barH);
		m_ListHit.Place(0, m_ListY, m_W, m_ListH);
		DZS_W.Place(m_FootLine, 0, m_H - footH, m_W, 1);
		m_FullButton.Place((m_W - m_FullButton.GetWidth()) / 2, m_H - footH + (footH - m_FullButton.GetHeight()) / 2);
		m_FullButton.SetTipAction(DZS_Texts.Get("catalog.full.open"), "catalog.full");
		LayoutList(dt);
	}

	protected void LayoutList(float dt)
	{
		float f = DZS_Scale.Factor();
		int n = m_P.ListCount();
		bool empty = n == 0;
		m_Empty.Show(empty);
		if (empty)
		{
			string icon, title, text, b1, b2;
			bool loading;
			m_P.EmptyState(icon, title, text, b1, b2, loading);
			m_Empty.Set(icon, title, text, b1, b2, loading);
			m_Empty.Place(0, 0, m_W);
			m_Empty.Update(dt);
		}
		ClampScroll();
		DZS_CatTile hovered = null;
		int rowsUsed = 0;
		int sectionsUsed = 0;
		if (!empty && m_SlotTop.Count() > 0)
		{
			float sh = DZS_Scale.Px(SECTION_H);
			int s = FirstSlot(m_Scroll / f);
			float bottom = (m_Scroll + m_ListH) / f;
			while (s < m_SlotTop.Count() && m_SlotTop[s] < bottom)
			{
				float sy = m_SlotTop[s] * f - m_Scroll;
				int idx = m_SlotEntry[s];
				if (idx < 0)
				{
					if (sectionsUsed >= m_Sections.Count())
						m_Sections.Insert(new DZS_CatSection(m_ListClip));
					DZS_CatSection sec = m_Sections[sectionsUsed];
					sectionsUsed++;
					sec.Show(true);
					string gk = m_SlotGroup[s];
					sec.Place(sy, m_W, sh, m_P.m_Store.GroupNameOf(m_P.m_Cat, gk), m_GroupCount.Get(gk));
				}
				else if (idx < n)
				{
					if (rowsUsed >= m_Rows.Count())
						m_Rows.Insert(new DZS_CatTile(m_ListClip, "row", m_TileOwner));
					DZS_CatTile row = m_Rows[rowsUsed];
					rowsUsed++;
					DZS_CatEntry e = m_P.ListAt(idx);
					row.Show(true);
					row.Bind(e);
					row.m_InHand = m_P.IsInHand(e);
					row.m_Fav = m_P.IsFavourite(e);
					row.m_Off = m_P.IsOffNow(e);
					row.SetPhoto(m_P.PhotoOf(e));
					row.m_Loading = m_P.PhotoPending(e);
					if (row.IsHovered())
						hovered = row;
					row.Place(0, sy, m_W);
					row.Refresh(m_P.SubText(e), dt);
				}
				s++;
			}
		}
		for (int k = rowsUsed; k < m_Rows.Count(); k++)
			m_Rows[k].Show(false);
		for (int j = sectionsUsed; j < m_Sections.Count(); j++)
			m_Sections[j].Show(false);
		string top = TopGroup();
		bool sticky = !empty && top != "";
		m_Sticky.Show(sticky);
		if (sticky)
			m_Sticky.Place(m_ListY, m_W, DZS_Scale.Px(SECTION_H), m_P.m_Store.GroupNameOf(m_P.m_Cat, top), m_GroupCount.Get(top));
		m_P.Hover(hovered);
		float total = m_ContentRef * f;
		bool bar = total > m_ListH && !empty;
		m_ScrollBar.Show(bar);
		if (bar)
		{
			float bh = Math.Max(DZS_Scale.Px(24), m_ListH * m_ListH / total);
			float by = (m_ListH - bh) * m_Scroll / (total - m_ListH);
			DZS_W.Place(m_ScrollBar, m_W - DZS_Scale.Px(4), m_ListY + by, DZS_Scale.Px(4), bh);
		}
	}

	DZS_CatTile RowOf(DZS_CatEntry e)
	{
		foreach (DZS_CatTile r : m_Rows)
		{
			if (r.IsShown() && r.m_Entry == e)
				return r;
		}
		return null;
	}

	float ListHeight() { return m_ListH; }
}
