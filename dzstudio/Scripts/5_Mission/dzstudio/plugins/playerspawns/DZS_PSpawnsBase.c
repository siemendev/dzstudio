// Player spawn points of a base (cfgplayerspawnpoints.xml of the vanilla mission or a mission folder) and the points
// the layer shows: the base's points with the project's moves and removals, plus the project's own points and groups.
// A section (fresh, hop, travel) holds groups of points and points in no group ("loose", group name "").
class DZS_PSpawnGroup : Managed
{
	string m_Section;
	string m_Name;
	// an own group of the project (its element), else ""
	string m_Elem;
	// a base group the project removes (its element), else ""
	string m_GoneElem;
	bool m_Gone;
	// carried over from the file, not editable here (DZS_KeptBlocks)
	bool m_Kept;

	string Key()
	{
		return m_Section + ":" + m_Name;
	}
}

class DZS_PSpawnPoint : Managed
{
	string m_Section;
	// "" for a point in no group
	string m_Group;
	float m_X;
	float m_Z;
	// the base point's text (key of a change); "" for an own point
	string m_BX;
	string m_BZ;
	// the state element for this point (own point, or a moved/removed base point), "" for an untouched base point
	string m_Elem;
	bool m_Own;
	bool m_Moved;
	bool m_Gone;
	// carried over from the file, not editable here: an own point of the file (m_Elem its block id) or a base point a
	// kept change touches
	bool m_Kept;

	string GroupKey()
	{
		return m_Section + ":" + m_Group;
	}

	string Key()
	{
		if (m_Kept && m_Own)
			return "k:" + m_Elem;
		if (m_Elem != "")
			return "e:" + m_Elem;
		return "b:" + m_Section + ":" + m_Group + ":" + m_BX + ":" + m_BZ;
	}
}

// Reads a base over several frames (the file parsed in slices), then builds it.
class DZS_PSpawnsLoad : Managed
{
	static const string FILE = "cfgplayerspawnpoints.xml";

	string m_Dir;
	protected ref DZS_PatchFiles m_Files;
	protected ref DZS_PatchFileRead m_Read;
	protected bool m_Begun;
	int m_Frames;
	float m_Slowest;

	void DZS_PSpawnsLoad(string dir)
	{
		m_Dir = dir;
		m_Files = new DZS_PatchFiles(dir);
		if (dir != "")
			m_Files.m_Over.Copy(DZS_ApplyStore.Originals(dir));
	}

	// One slice of about 'ms'; the base when it is read, else null.
	DZS_PSpawnsBase Step(float ms)
	{
		int t0 = TickCount(0);
		m_Frames++;
		DZS_PSpawnsBase done = null;
		if (m_Dir == "")
			done = new DZS_PSpawnsBase();
		else if (!m_Begun)
		{
			m_Begun = true;
			m_Read = m_Files.BeginRead(FILE);
			if (!m_Read)
				done = DZS_PSpawnsBase.From(m_Dir, m_Files);
		}
		else if (!m_Read || m_Files.StepRead(m_Read, t0, ms))
			done = DZS_PSpawnsBase.From(m_Dir, m_Files);
		m_Slowest = Math.Max(m_Slowest, (TickCount(0) - t0) / 10000.0);
		return done;
	}
}

class DZS_PSpawnsBase : Managed
{
	static const string FRESH = "fresh";
	static const string HOP = "hop";
	static const string TRAVEL = "travel";

	string m_Dir;
	ref array<ref DZS_PSpawnGroup> m_Groups = new array<ref DZS_PSpawnGroup>();
	ref array<ref DZS_PSpawnPoint> m_Points = new array<ref DZS_PSpawnPoint>();

	static array<string> Sections()
	{
		array<string> r = {FRESH, HOP, TRAVEL};
		return r;
	}

	// What a section is for, in the user's language.
	static string SectionTitle(string section)
	{
		if (section == FRESH)
			return DZS_Texts.Pick("Neuer Charakter", "Fresh spawn");
		if (section == HOP)
			return DZS_Texts.Pick("Serverwechsel", "Server hop");
		if (section == TRAVEL)
			return DZS_Texts.Pick("Reise", "Travel");
		return section;
	}

	static string GroupTitle(string section, string group)
	{
		string g = group;
		if (g == "")
			g = DZS_Texts.Pick("ohne Gruppe", "no group");
		string sec = SectionTitle(section);
		return sec + " · " + g;
	}

	static DZS_PSpawnsBase From(string dir, DZS_PatchFiles files)
	{
		DZS_PSpawnsBase b = new DZS_PSpawnsBase();
		b.m_Dir = dir;
		if (dir == "")
			return b;
		DZS_PatchFile f = files.Get(DZS_PSpawnsLoad.FILE);
		if (!f.Ok())
			return b;
		map<string, bool> seen = new map<string, bool>();
		foreach (DZS_XmlNode sec : f.m_Xml.m_Root.m_Children)
		{
			if (Sections().Find(sec.m_Name) < 0)
				continue;
			foreach (DZS_XmlNode bubbles : sec.m_Children)
			{
				if (bubbles.m_Name != "generator_posbubbles")
					continue;
				foreach (DZS_XmlNode n : bubbles.m_Children)
				{
					if (n.m_Name == "pos")
						b.AddPoint(seen, sec.m_Name, "", n);
					if (n.m_Name != "group")
						continue;
					string gname = n.Get("name");
					foreach (DZS_XmlNode p : n.m_Children)
					{
						if (p.m_Name == "pos")
							b.AddPoint(seen, sec.m_Name, gname, p);
					}
					b.AddGroup(seen, sec.m_Name, gname);
				}
			}
		}
		return b;
	}

	protected void AddGroup(map<string, bool> seen, string section, string name)
	{
		string key = "g:" + section + ":" + name;
		if (seen.Contains(key))
			return;
		seen.Set(key, true);
		DZS_PSpawnGroup g = new DZS_PSpawnGroup();
		g.m_Section = section;
		g.m_Name = name;
		m_Groups.Insert(g);
	}

	protected void AddPoint(map<string, bool> seen, string section, string group, DZS_XmlNode n)
	{
		if (!n.Has("x") || !n.Has("z"))
			return;
		if (group == "")
			AddGroup(seen, section, "");
		DZS_PSpawnPoint p = new DZS_PSpawnPoint();
		p.m_Section = section;
		p.m_Group = group;
		p.m_BX = n.Get("x");
		p.m_BZ = n.Get("z");
		p.m_X = p.m_BX.ToFloat();
		p.m_Z = p.m_BZ.ToFloat();
		m_Points.Insert(p);
	}

	// The layer's view: base groups and points with the project's state laid over them.
	void Effective(DZS_Instance inst, array<ref DZS_PSpawnGroup> groups, array<ref DZS_PSpawnPoint> points)
	{
		groups.Clear();
		points.Clear();
		map<string, DZS_PSpawnGroup> byKey = new map<string, DZS_PSpawnGroup>();
		map<string, string> goneGroups = new map<string, string>();
		array<string> gones = DZS_PSpawnsModel.Of(inst, DZS_PSpawnsModel.GONE);
		foreach (string gid : gones)
			goneGroups.Set(DZS_PSpawnsModel.Field(inst, gid, "section") + ":" + DZS_PSpawnsModel.Field(inst, gid, "name"), gid);
		foreach (DZS_PSpawnGroup bg : m_Groups)
		{
			DZS_PSpawnGroup cg = new DZS_PSpawnGroup();
			cg.m_Section = bg.m_Section;
			cg.m_Name = bg.m_Name;
			string ge;
			if (goneGroups.Find(cg.Key(), ge))
			{
				cg.m_GoneElem = ge;
				cg.m_Gone = true;
			}
			groups.Insert(cg);
			byKey.Set(cg.Key(), cg);
		}
		array<string> own = DZS_PSpawnsModel.Of(inst, DZS_PSpawnsModel.GROUP);
		foreach (string oid : own)
		{
			DZS_PSpawnGroup og = new DZS_PSpawnGroup();
			og.m_Section = DZS_PSpawnsModel.Field(inst, oid, "section");
			og.m_Name = DZS_PSpawnsModel.Field(inst, oid, "name");
			og.m_Elem = oid;
			groups.Insert(og);
			byKey.Set(og.Key(), og);
		}
		// base points the project moved or removed, by their base key
		map<string, string> touched = new map<string, string>();
		array<string> pts = DZS_PSpawnsModel.Of(inst, DZS_PSpawnsModel.POINT);
		foreach (string pid : pts)
		{
			if (DZS_PSpawnsModel.Field(inst, pid, "origin") != "base")
				continue;
			touched.Set(DZS_PSpawnsModel.BaseKey(inst, pid), pid);
		}
		foreach (DZS_PSpawnPoint bp : m_Points)
		{
			DZS_PSpawnPoint cp = new DZS_PSpawnPoint();
			cp.m_Section = bp.m_Section;
			cp.m_Group = bp.m_Group;
			cp.m_BX = bp.m_BX;
			cp.m_BZ = bp.m_BZ;
			cp.m_X = bp.m_X;
			cp.m_Z = bp.m_Z;
			string te = "";
			if (touched.Find(cp.m_Section + ":" + cp.m_Group + ":" + cp.m_BX + ":" + cp.m_BZ, te))
			{
				cp.m_Elem = te;
				if (DZS_PSpawnsModel.Field(inst, te, "gone") == "1")
					cp.m_Gone = true;
				else
				{
					cp.m_Moved = true;
					cp.m_X = DZS_PSpawnsModel.Field(inst, te, "x").ToFloat();
					cp.m_Z = DZS_PSpawnsModel.Field(inst, te, "z").ToFloat();
				}
			}
			DZS_PSpawnGroup pg = byKey.Get(cp.GroupKey());
			if (pg && pg.m_Gone)
				cp.m_Gone = true;
			points.Insert(cp);
		}
		foreach (string qid : pts)
		{
			if (DZS_PSpawnsModel.Field(inst, qid, "origin") == "base")
				continue;
			DZS_PSpawnPoint np = new DZS_PSpawnPoint();
			np.m_Section = DZS_PSpawnsModel.Field(inst, qid, "section");
			np.m_Group = DZS_PSpawnsModel.Field(inst, qid, "group");
			np.m_Elem = qid;
			np.m_Own = true;
			np.m_X = DZS_PSpawnsModel.Field(inst, qid, "x").ToFloat();
			np.m_Z = DZS_PSpawnsModel.Field(inst, qid, "z").ToFloat();
			points.Insert(np);
			if (!byKey.Contains(np.GroupKey()))
			{
				// an own point in no group of the base: its section's loose points
				DZS_PSpawnGroup lg = new DZS_PSpawnGroup();
				lg.m_Section = np.m_Section;
				lg.m_Name = np.m_Group;
				groups.Insert(lg);
				byKey.Set(lg.Key(), lg);
			}
		}
		Kept(inst, groups, byKey, points);
	}

	protected void Kept(DZS_Instance inst, array<ref DZS_PSpawnGroup> groups, map<string, DZS_PSpawnGroup> byKey, array<ref DZS_PSpawnPoint> points)
	{
		DZS_Json kept = DZS_KeptBlocks.From(inst);
		if (!kept)
			return;
		array<ref DZS_Json> kgr = DZS_KeptBlocks.Entries(kept, "changes", "playerSpawnGroup");
		foreach (DZS_Json kg : kgr)
		{
			DZS_Json gk = kg.Get("key");
			if (kg.GetStr("op") != "remove" || !gk || !gk.IsObj())
				continue;
			DZS_PSpawnGroup g = byKey.Get(gk.GetStr("section") + ":" + gk.GetStr("name"));
			if (!g || g.m_Elem != "")
				continue;
			g.m_Gone = true;
			g.m_Kept = true;
			foreach (DZS_PSpawnPoint gp : points)
			{
				if (!gp.m_Own && gp.GroupKey() == g.Key())
				{
					gp.m_Gone = true;
					gp.m_Kept = true;
				}
			}
		}
		array<string> kinds = {"playerSpawnPosition", "playerSpawnLoose"};
		foreach (string kind : kinds)
		{
			array<ref DZS_Json> kch = DZS_KeptBlocks.Entries(kept, "changes", kind);
			foreach (DZS_Json kc : kch)
			{
				DZS_Json key = kc.Get("key");
				string kx = DZS_KeptBlocks.Num(key, "x");
				string kz = DZS_KeptBlocks.Num(key, "z");
				if (kx == "" || kz == "")
					continue;
				string kgroup = "";
				if (kind == "playerSpawnPosition")
					kgroup = key.GetStr("group");
				foreach (DZS_PSpawnPoint bp : points)
				{
					if (bp.m_Own || bp.m_Section != key.GetStr("section") || bp.m_Group != kgroup)
						continue;
					if (Math.AbsFloat(bp.m_BX.ToFloat() - kx.ToFloat()) > 0.5 || Math.AbsFloat(bp.m_BZ.ToFloat() - kz.ToFloat()) > 0.5)
						continue;
					bp.m_Kept = true;
					DZS_Json to = kc.Get("to");
					if (kc.GetStr("op") == "remove")
						bp.m_Gone = true;
					else if (kc.GetStr("field") == "pos" && to && to.IsObj())
					{
						bp.m_Moved = true;
						if (DZS_KeptBlocks.Num(to, "x") != "")
							bp.m_X = DZS_KeptBlocks.Num(to, "x").ToFloat();
						if (DZS_KeptBlocks.Num(to, "z") != "")
							bp.m_Z = DZS_KeptBlocks.Num(to, "z").ToFloat();
					}
				}
			}
		}
		// own groups and points of the file the layer did not take over
		map<string, string> grpSection = new map<string, string>();
		map<string, string> grpName = new map<string, string>();
		array<ref DZS_Json> kgb = DZS_KeptBlocks.Entries(kept, "blocks", "playerSpawnGroup");
		foreach (DZS_Json gb : kgb)
		{
			DZS_Json gd = gb.Get("data");
			DZS_Json gpar = gb.Get("parent");
			if (!gd || !gd.IsObj() || !gpar || !gpar.IsObj())
				continue;
			grpSection.Set(gb.GetStr("id"), gpar.GetStr("section"));
			grpName.Set(gb.GetStr("id"), gd.GetStr("name"));
			string gkey = gpar.GetStr("section") + ":" + gd.GetStr("name");
			if (byKey.Contains(gkey))
				continue;
			DZS_PSpawnGroup ng = new DZS_PSpawnGroup();
			ng.m_Section = gpar.GetStr("section");
			ng.m_Name = gd.GetStr("name");
			ng.m_Kept = true;
			groups.Insert(ng);
			byKey.Set(gkey, ng);
		}
		foreach (string kind2 : kinds)
		{
			array<ref DZS_Json> kbl = DZS_KeptBlocks.Entries(kept, "blocks", kind2);
			foreach (DZS_Json kb : kbl)
			{
				DZS_Json d = kb.Get("data");
				string x = DZS_KeptBlocks.Num(d, "x");
				string z = DZS_KeptBlocks.Num(d, "z");
				if (x == "" || z == "")
					continue;
				DZS_Json par = kb.Get("parent");
				string section = "";
				string group = "";
				if (par && par.IsStr())
				{
					section = grpSection.Get(par.m_Str);
					group = grpName.Get(par.m_Str);
				}
				else if (par && par.IsObj())
				{
					section = par.GetStr("section");
					if (kind2 == "playerSpawnPosition")
						group = par.GetStr("group");
				}
				if (section == "")
					continue;
				DZS_PSpawnPoint kp = new DZS_PSpawnPoint();
				kp.m_Section = section;
				kp.m_Group = group;
				kp.m_Elem = kb.GetStr("id");
				kp.m_Own = true;
				kp.m_Kept = true;
				kp.m_X = x.ToFloat();
				kp.m_Z = z.ToFloat();
				points.Insert(kp);
				if (!byKey.Contains(kp.GroupKey()))
				{
					DZS_PSpawnGroup kg2 = new DZS_PSpawnGroup();
					kg2.m_Section = section;
					kg2.m_Name = group;
					kg2.m_Kept = true;
					groups.Insert(kg2);
					byKey.Set(kg2.Key(), kg2);
				}
			}
		}
	}
}
