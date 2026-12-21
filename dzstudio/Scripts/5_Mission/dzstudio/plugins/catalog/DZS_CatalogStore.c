// The entries of the catalog: the console list checked against the running game, plus the templates; in a PC
// project also the classes of the running game the list leaves out (mods and the rest of the game, DZS_Target).
// Loading runs in slices over several frames; until it is done the catalog shows "Loading catalog …".
class DZS_CatalogStore : Managed
{
	static const string LIST_IN_MOD = "dzstudio/data/console-list.txt";
	static const string LIST_IN_PROFILE = "$profile:dzstudio\\console-list.txt";
	static const int SLICE = 500;
	static const string MODS = "mods";
	// group of the game's own classes outside the console list
	static const string PC_GROUP = "#vanilla";
	static const float PC_SLICE_MS = 4;
	protected int m_Slice = SLICE;

	ref array<ref DZS_CatEntry> m_Objects;
	ref array<ref DZS_CatEntry> m_Templates;
	ref map<string, DZS_CatEntry> m_ByLow;
	ref array<DZS_CatEntry> m_All;          // objects and templates in the order without search text
	ref array<ref DZS_CatGroup> m_Groups;   // in the order of the list
	protected ref map<string, ref array<DZS_CatGroup>> m_GroupsByCat;
	protected ref map<string, DZS_CatGroup> m_GroupByKey;
	protected ref array<string> m_Lines;
	protected int m_Next;
	protected int m_Stage;                  // 0 read, 1 check, 2 index, 3 ready
	protected int m_Dropped;
	protected float m_StartedAt;
	float m_ReadyAfter = -1;
	protected bool m_German;
	// typo index: every word of every entry once, with its codes
	protected ref array<string> m_Words;
	protected ref array<ref array<int>> m_WordCodes;
	protected ref map<string, int> m_WordIndex;
	// PC entries: read once per session from the game's config, shown while a PC project is shown
	protected ref array<ref DZS_CatEntry> m_Pc = new array<ref DZS_CatEntry>();
	protected ref map<string, DZS_CatEntry> m_PcByLow = new map<string, DZS_CatEntry>();
	protected ref array<ref DZS_CatGroup> m_PcGroups = new array<ref DZS_CatGroup>();
	protected ref map<string, DZS_CatGroup> m_PcGroupByKey = new map<string, DZS_CatGroup>();
	protected ref map<string, string> m_ModNames;
	protected ref map<string, ref DZS_CatEntry> m_Loose = new map<string, ref DZS_CatEntry>();
	protected ref array<string> m_SpawnBases;
	protected ref array<string> m_Excluded;
	protected int m_PcStage;                // 0 not read, 1 reading, 2 read
	protected int m_PcRoot;
	protected int m_PcNext;
	protected int m_PcFrames;
	protected int m_PcSeen;
	protected float m_PcMs;
	protected bool m_PcWanted;
	protected bool m_PcShown;
	protected int m_ModsCount;
	int m_GroupRev;

	void DZS_CatalogStore()
	{
		m_Objects = new array<ref DZS_CatEntry>();
		m_Templates = new array<ref DZS_CatEntry>();
		m_ByLow = new map<string, DZS_CatEntry>();
		m_All = new array<DZS_CatEntry>();
		m_Groups = new array<ref DZS_CatGroup>();
		m_GroupsByCat = new map<string, ref array<DZS_CatGroup>>();
		m_GroupByKey = new map<string, DZS_CatGroup>();
		m_Words = new array<string>();
		m_WordCodes = new array<ref array<int>>();
		m_WordIndex = new map<string, int>();
		m_German = DZS_Texts.IsGerman();
		m_SpawnBases = {"CarScript", "BoatScript", "AnimalBase", "DayZInfected"};
		m_Excluded = {"Man", "Transport", "ThingEffect", "EffectArea", "Head_Default", "MaleHands_Base", "FemaleHands_Base", "MaleLegs_Base", "FemaleLegs_Base", "MaleFeet_Base", "FemaleFeet_Base", "MaleTorso_Base", "FemaleTorso_Base"};
	}

	bool IsReady() { return m_Stage >= 3; }
	protected int m_NameRev;
	int CountObjects() { return m_Objects.Count(); }

	void Start()
	{
		m_StartedAt = GetGame().GetTickTime();
		string slice;
		if (GetCLIParam("dzsCatalogSlice", slice) && slice.ToInt() > 0)
			m_Slice = slice.ToInt();
		m_Lines = new array<string>();
		string path = LIST_IN_MOD;
		if (FileExist(LIST_IN_PROFILE))
		{
			int own = ListFormat(LIST_IN_PROFILE);
			int bundled = ListFormat(LIST_IN_MOD);
			if (own >= bundled)
				path = LIST_IN_PROFILE;
			else
				DZS_Log.Warn("catalog: " + LIST_IN_PROFILE + " is in an older format than the bundled list and is not used");
		}
		FileHandle fh = OpenFile(path, FileMode.READ);
		if (!fh)
		{
			DZS_Log.Error("catalog: console list not found at " + path);
			m_Stage = 2;
			return;
		}
		string line;
		while (FGets(fh, line) >= 0)
			m_Lines.Insert(line);
		CloseFile(fh);
		DZS_Log.Info("catalog: console list " + path + ", " + m_Lines.Count() + " lines");
		m_Stage = 1;
		m_Next = 0;
	}

	// Format number from the first line ("# dzstudio console-list 2 · …"); 1 without one.
	static int ListFormat(string path)
	{
		FileHandle fh = OpenFile(path, FileMode.READ);
		if (!fh)
			return 0;
		string line;
		FGets(fh, line);
		CloseFile(fh);
		string head = "# dzstudio console-list ";
		if (line.IndexOf(head) != 0)
			return 1;
		string rest = line.Substring(head.Length(), line.Length() - head.Length());
		array<string> parts = new array<string>();
		rest.Split(" ", parts);
		if (parts.Count() == 0 || parts[0].ToInt() < 1)
			return 1;
		return parts[0].ToInt();
	}

	// One slice of work per frame; true when PC entries came in or went out of the ready catalog.
	bool Step()
	{
		if (m_Stage == 1)
		{
			int end = Math.Min(m_Lines.Count(), m_Next + m_Slice);
			for (int i = m_Next; i < end; i++)
				CheckLine(m_Lines[i]);
			m_Next = end;
			if (m_Next >= m_Lines.Count())
			{
				m_Stage = 2;
				m_Lines = null;
			}
			return false;
		}
		if (m_Stage == 2)
		{
			Finish();
			m_Stage = 3;
			return false;
		}
		if (m_Stage < 3)
			return false;
		if (m_PcWanted && m_PcStage < 2)
		{
			ScanStep();
			return false;
		}
		if (m_PcStage == 2 && m_PcWanted != m_PcShown)
		{
			ShowPc(m_PcWanted);
			return true;
		}
		return false;
	}

	protected void CheckLine(string line)
	{
		if (line.IndexOf("#group\t") == 0)
		{
			AddGroup(line);
			return;
		}
		if (line == "" || line.IndexOf("#") == 0)
			return;
		line.Replace((13).AsciiToString(), "");
		array<string> p = Fields(line);
		if (p.Count() < 2)
			return;
		string key = p[0];
		DZS_CatEntry e = new DZS_CatEntry();
		e.m_Key = key;
		e.m_Low = key;
		e.m_Low.ToLower();
		e.m_Cat = p[1];
		if (p.Count() >= 5)
			e.m_Group = p[4];
		if (key.Contains("\\") || key.Contains("/"))
		{
			if (!FileExist(key))
			{
				m_Dropped++;
				return;
			}
			e.m_Model = key;
		}
		else
		{
			e.m_Root = RootOf(key);
			if (e.m_Root == "")
			{
				m_Dropped++;
				return;
			}
			string model;
			GetGame().ConfigGetText(e.m_Root + " " + key + " model", model);
			if (model == "" || !FileExist(TrimSlash(model)))
			{
				m_Dropped++;
				return;
			}
			e.m_Model = model;
		}
		string listName = "";
		if (p.Count() >= 4)
		{
			if (m_German)
				listName = p[2];
			else
				listName = p[3];
		}
		e.m_Name = DZS_Texts.Shown(GameName(e, listName));
		e.m_BaseName = e.m_Name;
		m_Objects.Insert(e);
		m_ByLow.Set(e.m_Low, e);
	}

	// Tab-separated fields with empty ones kept (Split drops them).
	static array<string> Fields(string line)
	{
		array<string> r = new array<string>();
		int at = 0;
		int n = line.Length();
		while (true)
		{
			int tab = line.IndexOfFrom(at, "\t");
			if (tab < 0)
			{
				if (at < n)
					r.Insert(line.Substring(at, n - at));
				else
					r.Insert("");
				return r;
			}
			r.Insert(line.Substring(at, tab - at));
			at = tab + 1;
		}
		return r;
	}

	// "#group<TAB>category<TAB>group<TAB>German<TAB>English"
	protected void AddGroup(string line)
	{
		line.Replace((13).AsciiToString(), "");
		array<string> p = Fields(line);
		if (p.Count() < 5)
			return;
		string id = p[1] + "/" + p[2];
		if (m_GroupByKey.Contains(id))
			return;
		DZS_CatGroup g = new DZS_CatGroup();
		g.m_Cat = p[1];
		g.m_Key = p[2];
		if (m_German)
			g.m_Name = p[3];
		else
			g.m_Name = p[4];
		m_Groups.Insert(g);
		m_GroupByKey.Set(id, g);
		if (!m_GroupsByCat.Contains(g.m_Cat))
			m_GroupsByCat.Set(g.m_Cat, new array<DZS_CatGroup>());
		m_GroupsByCat.Get(g.m_Cat).Insert(g);
	}

	// Groups of a category in the order of the list; empty for a category without groups.
	array<DZS_CatGroup> GroupsOf(string cat)
	{
		array<DZS_CatGroup> r = m_GroupsByCat.Get(cat);
		if (!r)
			return new array<DZS_CatGroup>();
		return r;
	}

	// Name of the entry's group; "" if the list names none.
	string GroupName(DZS_CatEntry e)
	{
		if (e.m_Group == "")
			return "";
		DZS_CatGroup g = m_GroupByKey.Get(e.m_Cat + "/" + e.m_Group);
		if (!g)
			return "";
		return g.m_Name;
	}

	// Name of a group of a category; "" if the list names none.
	string GroupNameOf(string cat, string key)
	{
		DZS_CatGroup g = m_GroupByKey.Get(cat + "/" + key);
		if (!g)
			return "";
		return g.m_Name;
	}

	static string TrimSlash(string path)
	{
		if (path.IndexOf("\\") == 0)
			return path.Substring(1, path.Length() - 1);
		return path;
	}

	static string RootOf(string cls)
	{
		if (GetGame().ConfigIsExisting("CfgVehicles " + cls))
			return "CfgVehicles";
		if (GetGame().ConfigIsExisting("CfgWeapons " + cls))
			return "CfgWeapons";
		if (GetGame().ConfigIsExisting("CfgMagazines " + cls))
			return "CfgMagazines";
		return "";
	}

	// The game's name, else the list's, else the readable class or file name.
	protected string GameName(DZS_CatEntry e, string listName)
	{
		if (e.m_Root != "")
		{
			string shown;
			GetGame().ConfigGetText(e.m_Root + " " + e.m_Key + " displayName", shown);
			if (DZS_CatText.IsUsableName(shown))
				return shown;
		}
		if (DZS_CatText.IsUsableName(listName))
			return listName;
		return DZS_CatText.Readable(e.m_Key);
	}

	// An image source's name in the game's language comes first. Returns how many changed.
	int ApplySourceNames(array<ref DZS_ImageSource> sources)
	{
		int changed = 0;
		foreach (DZS_CatEntry e : m_Objects)
		{
			string want = e.m_BaseName;
			foreach (DZS_ImageSource s : sources)
			{
				string got = s.GetName(e.m_Key, m_German);
				if (DZS_CatText.IsUsableName(got))
				{
					want = got;
					break;
				}
			}
			want = DZS_Texts.Shown(want);
			if (want != e.m_Name)
			{
				e.m_Name = want;
				m_NameRev++;
				Index(e);
				changed++;
			}
		}
		return changed;
	}

	protected void Finish()
	{
		foreach (DZS_CatEntry e : m_Objects)
			Index(e);
		Reorder();
		m_ReadyAfter = GetGame().GetTickTime() - m_StartedAt;
		DZS_Log.Info("catalog: " + m_Objects.Count() + " objects offered, " + m_Dropped + " not in this game, ready after " + Math.Round(m_ReadyAfter * 1000) + " ms");
	}

	void Index(DZS_CatEntry e)
	{
		e.m_NameF = DZS_CatText.Fold(e.m_Name);
		e.m_NameWords = DZS_CatText.Words(e.m_Name);
		e.m_NameJoin = DZS_CatText.Joined(e.m_NameWords);
		e.m_WordIds = new array<int>();
		if (e.m_IsTemplate)
		{
			e.m_ClassF = "";
			e.m_ClassWords = new array<string>();
			e.m_ClassJoin = "";
		}
		else
		{
			e.m_ClassF = DZS_CatText.Fold(e.m_Key);
			e.m_ClassWords = DZS_CatText.Words(e.m_Key);
			e.m_ClassJoin = DZS_CatText.Joined(e.m_ClassWords);
		}
		foreach (string w : e.m_NameWords)
			e.m_WordIds.Insert(WordId(w));
		foreach (string cw : e.m_ClassWords)
			e.m_WordIds.Insert(WordId(cw));
	}

	protected int WordId(string w)
	{
		int id;
		if (m_WordIndex.Find(w, id))
			return id;
		id = m_Words.Count();
		m_Words.Insert(w);
		array<int> t217 = DZS_CatTypo.Codes(w);
		m_WordCodes.Insert(t217);
		m_WordIndex.Set(w, id);
		return id;
	}

	// Order without search text: game name (folded), then class name.
	void Reorder()
	{
		m_All.Clear();
		array<string> keys = new array<string>();
		array<DZS_CatEntry> all = new array<DZS_CatEntry>();
		foreach (DZS_CatEntry o : m_Objects)
			all.Insert(o);
		foreach (DZS_CatEntry t : m_Templates)
			all.Insert(t);
		for (int i = 0; i < all.Count(); i++)
		{
			DZS_CatEntry e = all[i];
			string cls = e.m_ClassF;
			keys.Insert(e.m_NameF + "\t" + cls + "\t" + i.ToString());
		}
		keys.Sort();
		for (int k = 0; k < keys.Count(); k++)
		{
			array<string> parts = new array<string>();
			keys[k].Split("\t", parts);
			DZS_CatEntry s = all[parts[parts.Count() - 1].ToInt()];
			s.m_Base = k;
			m_All.Insert(s);
		}
	}

	protected ref map<string, int> m_NameCounts;
	protected string m_NameCountsSig;

	// Objects (not templates) per game name; counted again when the list or a name changed.
	int NameCount(string name)
	{
		int nObj = m_Objects.Count();
		string sObj = nObj.ToString();
		string sRev = m_NameRev.ToString();
		string sig = sObj + "|" + sRev;
		if (!m_NameCounts || sig != m_NameCountsSig)
		{
			m_NameCounts = new map<string, int>();
			m_NameCountsSig = sig;
			foreach (DZS_CatEntry e : m_Objects)
				m_NameCounts.Set(e.m_Name, m_NameCounts.Get(e.m_Name) + 1);
		}
		return m_NameCounts.Get(name);
	}

	DZS_CatEntry Find(string key)
	{
		string low = key;
		low.ToLower();
		return m_ByLow.Get(low);
	}

	// ---- PC projects ----

	void SetPc(bool pc)
	{
		m_PcWanted = pc;
	}

	bool PcShown() { return m_PcShown; }

	// A PC project whose entries are still being read.
	bool PcLoading() { return m_PcWanted && !m_PcShown; }

	int CountMods() { return m_ModsCount; }

	// Every class of the three roots once, a few milliseconds per frame.
	protected void ScanStep()
	{
		if (m_PcStage == 0)
		{
			m_PcStage = 1;
			ReadModNames();
		}
		int t0 = TickCount(0);
		m_PcFrames++;
		array<string> roots = {"CfgVehicles", "CfgWeapons", "CfgMagazines"};
		while (m_PcRoot < roots.Count())
		{
			string root = roots[m_PcRoot];
			int n = GetGame().ConfigGetChildrenCount(root);
			while (m_PcNext < n)
			{
				string cls;
				GetGame().ConfigGetChildName(root, m_PcNext, cls);
				m_PcNext++;
				m_PcSeen++;
				ScanClass(root, cls);
				if (m_PcNext % 32 == 0 && (TickCount(0) - t0) / 10000.0 >= PC_SLICE_MS)
				{
					m_PcMs += (TickCount(0) - t0) / 10000.0;
					return;
				}
			}
			m_PcRoot++;
			m_PcNext = 0;
		}
		m_PcMs += (TickCount(0) - t0) / 10000.0;
		m_PcStage = 2;
		SortPcGroups();
		int spawns = 0;
		foreach (DZS_CatEntry e : m_Pc)
		{
			if (e.m_Cat != MODS)
				spawns++;
		}
		m_ModsCount = m_Pc.Count() - spawns;
		DZS_Log.Info("catalog: PC entries " + m_Pc.Count() + " (" + spawns + " vehicles and AI) in " + m_PcGroups.Count() + " group(s) from " + m_PcSeen + " classes, " + m_PcFrames + " frames, " + Math.Round(m_PcMs) + " ms");
	}

	// The rules of the console list's generator (editor/mod-tools/catalog/build_catalog.py) without the list: items
	// with scope 2, buildings with scope 1 or 2, drivable vehicles, animals and infected (scope 2) only under
	// "Vehicles and AI", never figures, other vehicles, effects, parts of figures, base or test classes.
	protected void ScanClass(string root, string cls)
	{
		string low = cls;
		low.ToLower();
		if (m_ByLow.Contains(low) || m_PcByLow.Contains(low) || IsBaseOrTest(low))
			return;
		string path = root + " " + cls;
		int scope = GetGame().ConfigGetInt(path + " scope");
		if (scope < 1)
			return;
		string model;
		GetGame().ConfigGetText(path + " model", model);
		string lm = model;
		lm.ToLower();
		if (lm == "" || (lm.Length() > 4 && lm.Substring(lm.Length() - 4, 4) == ".bmp"))
			return;
		TStringArray chain = new TStringArray();
		GetGame().ConfigGetFullPath(path, chain);
		string cat = MODS;
		string group;
		bool item = root != "CfgVehicles" || chain.Find("Inventory_Base") >= 0;
		if (AnyIn(chain, m_SpawnBases))
		{
			if (scope != 2)
				return;
			cat = "spawns";
			if (chain.Find("AnimalBase") >= 0)
				group = "animals";
			else if (chain.Find("DayZInfected") < 0)
				group = "vehicles";
		}
		else
		{
			if (AnyIn(chain, m_Excluded))
				return;
			bool structure = chain.Find("House") >= 0 || chain.Find("Building") >= 0;
			if (item && scope != 2)
				return;
			if (!item && !structure)
				return;
		}
		if (!FileExist(TrimSlash(model)))
			return;
		DZS_CatEntry e = new DZS_CatEntry();
		e.m_Key = cls;
		e.m_Low = low;
		e.m_Root = root;
		e.m_Model = model;
		e.m_Cat = cat;
		e.m_Group = group;
		string folder = ModFolder(path, model);
		string key = folder;
		key.ToLower();
		e.m_Badge = "MOD";
		if (key == PC_GROUP)
			e.m_Badge = "PC";
		if (cat == MODS)
		{
			e.m_Group = key;
			EnsurePcGroup(key, folder);
			if (item)
				e.m_Icon = "package";
			else
				e.m_Icon = "house";
		}
		e.m_Name = DZS_Texts.Shown(GameName(e, ""));
		e.m_BaseName = e.m_Name;
		Index(e);
		m_Pc.Insert(e);
		m_PcByLow.Set(low, e);
	}

	protected static bool AnyIn(TStringArray chain, array<string> names)
	{
		foreach (string n : names)
		{
			if (chain.Find(n) >= 0)
				return true;
		}
		return false;
	}

	// Base and test classes by their name (the generator's rule).
	static bool IsBaseOrTest(string low)
	{
		if (low.IndexOf("house") == 0 || low.IndexOf("building") == 0 || low.IndexOf("cluttercutter") == 0 || low.Contains("test"))
			return true;
		return low.Length() >= 4 && low.Substring(low.Length() - 4, 4) == "base";
	}

	// The mod of a class: the first folder of its model path ("\DNA_Keycards\…"); a model of the game with textures
	// of a mod counts for that mod. PC_GROUP for the game's own classes.
	protected string ModFolder(string path, string model)
	{
		string folder = FirstFolder(model);
		string low = folder;
		low.ToLower();
		if (low != "dz" && low != "")
			return folder;
		TStringArray tex = new TStringArray();
		GetGame().ConfigGetTextArray(path + " hiddenSelectionsTextures", tex);
		foreach (string t : tex)
		{
			string tf = FirstFolder(t);
			string tl = tf;
			tl.ToLower();
			if (tf != "" && tl != "dz")
				return tf;
		}
		return PC_GROUP;
	}

	static string FirstFolder(string path)
	{
		string p = path;
		p.Replace("/", "\\");
		p = TrimSlash(p);
		int slash = p.IndexOf("\\");
		if (slash <= 0)
			return "";
		return p.Substring(0, slash);
	}

	// Names of the loaded mods by folder (CfgMods: dir and name).
	protected void ReadModNames()
	{
		m_ModNames = new map<string, string>();
		int n = GetGame().ConfigGetChildrenCount("CfgMods");
		for (int i = 0; i < n; i++)
		{
			string c;
			GetGame().ConfigGetChildName("CfgMods", i, c);
			string dir, name;
			GetGame().ConfigGetText("CfgMods " + c + " dir", dir);
			GetGame().ConfigGetText("CfgMods " + c + " name", name);
			dir.ToLower();
			if (dir.IndexOf("@") == 0)
				dir = dir.Substring(1, dir.Length() - 1);
			if (dir != "" && DZS_CatText.IsUsableName(name))
				m_ModNames.Set(dir, name);
		}
	}

	protected void EnsurePcGroup(string key, string folder)
	{
		if (m_PcGroupByKey.Contains(key))
			return;
		DZS_CatGroup g = new DZS_CatGroup();
		g.m_Cat = MODS;
		g.m_Key = key;
		if (key == PC_GROUP)
			g.m_Name = DZS_Texts.Get("catalog.group.pcVanilla");
		else if (m_ModNames.Contains(key))
			g.m_Name = m_ModNames.Get(key);
		else
			g.m_Name = DZS_CatText.Readable(folder);
		m_PcGroups.Insert(g);
		m_PcGroupByKey.Set(key, g);
	}

	// The game's own classes first, then the mods by name.
	protected void SortPcGroups()
	{
		array<string> keys = new array<string>();
		for (int i = 0; i < m_PcGroups.Count(); i++)
		{
			DZS_CatGroup g = m_PcGroups[i];
			string first = "1";
			if (g.m_Key == PC_GROUP)
				first = "0";
			keys.Insert(first + DZS_CatText.Fold(g.m_Name) + "\t" + i.ToString());
		}
		keys.Sort();
		array<ref DZS_CatGroup> sorted = new array<ref DZS_CatGroup>();
		foreach (string k : keys)
		{
			array<string> parts = new array<string>();
			k.Split("\t", parts);
			sorted.Insert(m_PcGroups[parts[parts.Count() - 1].ToInt()]);
		}
		m_PcGroups = sorted;
	}

	protected void ShowPc(bool on)
	{
		m_PcShown = on;
		m_GroupRev++;
		m_NameRev++;
		if (on)
		{
			foreach (DZS_CatEntry e : m_Pc)
			{
				m_Objects.Insert(e);
				m_ByLow.Set(e.m_Low, e);
			}
			array<DZS_CatGroup> mods = new array<DZS_CatGroup>();
			foreach (DZS_CatGroup g : m_PcGroups)
			{
				m_Groups.Insert(g);
				m_GroupByKey.Set(g.m_Cat + "/" + g.m_Key, g);
				mods.Insert(g);
			}
			m_GroupsByCat.Set(MODS, mods);
		}
		else
		{
			for (int i = m_Objects.Count() - 1; i >= 0; i--)
			{
				if (m_Objects[i].m_Badge == "")
					continue;
				m_ByLow.Remove(m_Objects[i].m_Low);
				m_Objects.RemoveOrdered(i);
			}
			for (int k = m_Groups.Count() - 1; k >= 0; k--)
			{
				if (m_Groups[k].m_Cat != MODS)
					continue;
				m_GroupByKey.Remove(m_Groups[k].m_Cat + "/" + m_Groups[k].m_Key);
				m_Groups.RemoveOrdered(k);
			}
			m_GroupsByCat.Remove(MODS);
		}
		Reorder();
		DZS_Log.Info("catalog: PC entries " + DZS_Str.Bool(on) + ", " + m_Objects.Count() + " objects offered");
	}

	// An entry outside the list for a class or model path the game knows (pipette and taking into the hand in a PC
	// project; figures excluded); null when the game does not know it. Never listed or searched.
	DZS_CatEntry Loose(string key)
	{
		DZS_CatEntry e = Find(key);
		if (e)
			return e;
		string low = key;
		low.ToLower();
		DZS_CatEntry l = m_Loose.Get(low);
		if (l)
			return l;
		l = new DZS_CatEntry();
		l.m_Low = low;
		l.m_Cat = MODS;
		l.m_Badge = "PC";
		if (DZS_Obj.IsModelPath(key))
		{
			if (!FileExist(TrimSlash(key)))
				return null;
			l.m_Key = key;
			l.m_Model = key;
		}
		else
		{
			string cls = DZS_ClassDir.Find(key);
			if (cls == "")
				return null;
			string root = RootOf(cls);
			if (root == "")
				return null;
			string model;
			GetGame().ConfigGetText(root + " " + cls + " model", model);
			if (model == "" || !FileExist(TrimSlash(model)))
				return null;
			TStringArray chain = new TStringArray();
			GetGame().ConfigGetFullPath(root + " " + cls, chain);
			if (chain.Find("Man") >= 0)
				return null;
			l.m_Key = cls;
			l.m_Root = root;
			l.m_Model = model;
			if (ModFolder(root + " " + cls, model) != PC_GROUP)
				l.m_Badge = "MOD";
		}
		l.m_Name = DZS_Texts.Shown(GameName(l, ""));
		l.m_BaseName = l.m_Name;
		Index(l);
		m_Loose.Set(low, l);
		return l;
	}

	// Whether the running game knows a key of the favourites or recent entries, listed now or not.
	bool GameKnows(string key)
	{
		if (Find(key) || m_PcByLow.Contains(key))
			return true;
		if (key.IndexOf("tpl:") == 0)
			return false;
		if (DZS_Obj.IsModelPath(key))
			return FileExist(TrimSlash(key));
		return DZS_ClassDir.Find(key) != "";
	}

	// ---- templates ----

	DZS_CatEntry AddTemplate(string id, string name, int count, int missing)
	{
		DZS_CatEntry e = new DZS_CatEntry();
		e.m_IsTemplate = true;
		e.m_TplId = id;
		e.m_Key = "tpl:" + id;
		e.m_Low = e.m_Key;
		e.m_Cat = "templates";
		e.m_Name = name;
		e.m_TplCount = count;
		e.m_TplMissing = missing;
		Index(e);
		m_Templates.Insert(e);
		m_ByLow.Set(e.m_Low, e);
		return e;
	}

	void RemoveTemplate(string id)
	{
		for (int i = 0; i < m_Templates.Count(); i++)
		{
			if (m_Templates[i].m_TplId == id)
			{
				m_ByLow.Remove(m_Templates[i].m_Low);
				m_Templates.RemoveOrdered(i);
				break;
			}
		}
		Reorder();
	}

	void RenameTemplate(string id, string name)
	{
		foreach (DZS_CatEntry t : m_Templates)
		{
			if (t.m_TplId == id)
			{
				t.m_Name = name;
				Index(t);
			}
		}
		Reorder();
	}

	// ---- search ----

	// Typo hits: ids of words whose beginning is within 1 change (4+ letters) or 2 (8+ letters).
	protected map<int, bool> TypoWords(string q)
	{
		int n = q.Length();
		if (n < 4)
			return null;
		int k = 1;
		if (n >= 8)
			k = 2;
		array<int> qc = DZS_CatTypo.Codes(q);
		map<int, bool> r = new map<int, bool>();
		for (int i = 0; i < m_Words.Count(); i++)
		{
			array<int> wc = m_WordCodes[i];
			if (wc.Count() < n - k)
				continue;
			if (k == 1 && qc[0] != wc[0] && qc[1] != wc[1] && qc[0] != wc[1] && qc[1] != wc[0])
				continue;
			if (DZS_CatTypo.PrefixWithin(qc, wc, k))
				r.Set(i, true);
		}
		return r;
	}

	// Entries of a scope (all, favourites, recent, a category or one of its groups) matching the text, in the order
	// of the search (weakest word counts, then the order without search text).
	DZS_CatResult Search(string text, array<DZS_CatEntry> scope, bool keepScopeOrder)
	{
		DZS_CatResult res = new DZS_CatResult();
		array<string> want = new array<string>();
		array<string> skip = new array<string>();
		DZS_CatSearch.Parse(text, want, skip);
		array<ref map<int, bool>> typos = new array<ref map<int, bool>>();
		foreach (string w : want)
			typos.Insert(TypoWords(w));
		array<int> keys = new array<int>();
		array<DZS_CatEntry> hits = new array<DZS_CatEntry>();
		for (int i = 0; i < scope.Count(); i++)
		{
			DZS_CatEntry e = scope[i];
			bool excluded = false;
			foreach (string s : skip)
			{
				if (s != "" && DZS_CatSearch.Hits(e, s))
				{
					excluded = true;
					break;
				}
			}
			if (excluded)
				continue;
			int worst = 0;
			for (int j = 0; j < want.Count(); j++)
			{
				int lv = DZS_CatSearch.Level(e, want[j], typos[j]);
				if (lv > worst)
					worst = lv;
				if (worst == DZS_CatSearch.NO_HIT)
					break;
			}
			if (worst == DZS_CatSearch.NO_HIT)
				continue;
			int order = e.m_Base;
			if (keepScopeOrder)
				order = i;
			if (want.Count() == 0 || keepScopeOrder)
				worst = 0;
			keys.Insert(worst * 100000 + order);
			hits.Insert(e);
		}
		map<int, DZS_CatEntry> byKey = new map<int, DZS_CatEntry>();
		for (int h = 0; h < keys.Count(); h++)
			byKey.Set(keys[h], hits[h]);
		keys.Sort();
		foreach (int key : keys)
			res.m_Items.Insert(byKey.Get(key));
		if (want.Count() > 0)
		{
			string first = want[0];
			res.m_HitLen = first.Length();
			foreach (DZS_CatEntry he : res.m_Items)
			{
				int at = he.m_NameF.IndexOf(first);
				if (at >= 0)
					res.m_HitAt.Set(he, at);
			}
		}
		return res;
	}
}
