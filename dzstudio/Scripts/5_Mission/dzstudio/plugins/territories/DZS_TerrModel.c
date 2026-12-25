// The Territories layer: where animals and infected live. A kind is one thing — a herd (event AnimalX + territory
// type X in cfgenvironment.xml + its env file) or an infected category (event InfectedX + zones named InfectedX in
// zombie_territories.xml). State: own zones (in a base territory or an own one), own territories, changes to base
// zones (moved, resized, counts, removed). Saved as a building-block fragment in project.plugins.territories.
class DZS_TerrZone : Managed
{
	string m_File;
	string m_Color;
	string m_Name;
	float m_X;
	float m_Z;
	float m_R;
	string m_Dmin;
	string m_Dmax;
	string m_Smin;
	string m_Smax;
	// the kind the zone belongs to: "infected:InfectedCity", "herd:Wolf", "ambient:AmbientHare"
	string m_Kind;
	string m_BX;
	string m_BZ;
	string m_BR;
	string m_BDmin;
	string m_BDmax;
	string m_Elem;
	bool m_Own;
	bool m_Changed;
	bool m_Gone;
	// carried over from the file, not editable here (DZS_KeptBlocks): an own zone of the file (m_Elem its block id) or
	// a base zone a kept change touches
	bool m_Kept;

	string Key()
	{
		if (m_Kept && m_Own)
			return "k:" + m_Elem;
		if (m_Own)
			return "e:" + m_Elem;
		return "b:" + m_File + ":" + m_Name + ":" + m_BX + ":" + m_BZ;
	}
}

class DZS_TerrKind : Managed
{
	string m_Id;
	string m_Label;
	string m_Event;
	string m_File;
	// a colour of a territory holding this kind's zones (infected), "" for herds (one territory per herd)
	string m_Color;
	ref array<string> m_Classes = new array<string>();
	string m_Nominal;
	string m_BaseNominal;
}

class DZS_TerrModel
{
	static const string PLUGIN = "territories";
	static const string ZONE = "territories:zone";
	static const string TERR = "territories:territory";
	static const string CHANGE = "territories:change";
	static const string OP = "territories:edit";
	static const string ZOMBIES = "env/zombie_territories.xml";

	static array<string> Of(DZS_Instance inst, string kind)
	{
		return DZS_SpawnsModel.Of(inst, kind);
	}

	static string Field(DZS_Instance inst, string id, string key)
	{
		return DZS_SpawnsModel.Field(inst, id, key);
	}

	static void Num(DZS_Json o, string key, string text)
	{
		DZS_Json v = DZS_Json.Num(text);
		o.Set(key, v);
	}

	static void Str(DZS_Json o, string key, string text)
	{
		DZS_Json v = DZS_Json.Str(text);
		o.Set(key, v);
	}

	static DZS_Json ZoneData(DZS_LayerSrc s, string id)
	{
		DZS_Json d = DZS_Json.Obj();
		Str(d, "name", s.Field(id, "name"));
		Num(d, "smin", Or(s.Field(id, "smin"), "0"));
		Num(d, "smax", Or(s.Field(id, "smax"), "0"));
		Num(d, "dmin", Or(s.Field(id, "dmin"), "0"));
		Num(d, "dmax", Or(s.Field(id, "dmax"), "0"));
		Num(d, "x", s.Field(id, "x"));
		Num(d, "z", s.Field(id, "z"));
		Num(d, "r", s.Field(id, "r"));
		return d;
	}

	static string Or(string a, string b)
	{
		if (a == "")
			return b;
		return a;
	}

	static DZS_Json ZoneKey(string file, string name, string x, string z)
	{
		DZS_Json k = DZS_Json.Obj();
		Str(k, "file", file);
		Str(k, "name", name);
		Num(k, "x", x);
		Num(k, "z", z);
		return k;
	}

	static void SetChange(DZS_Json changes, DZS_Json key, string field, string from, string to)
	{
		if (to == "" || to == from)
			return;
		DZS_Json c = DZS_Json.Obj();
		Str(c, "op", "set");
		Str(c, "block", "territoryZone");
		c.Set("key", key);
		Str(c, "field", field);
		if (from != "")
			Num(c, "from", from);
		Num(c, "to", to);
		changes.Add(c);
	}

	static DZS_Json Fragment(DZS_Instance inst)
	{
		return Build(DZS_LayerSrc.Of(inst));
	}

	static DZS_Json Build(DZS_LayerSrc s)
	{
		DZS_Json blocks = DZS_Json.Arr();
		DZS_Json changes = DZS_Json.Arr();
		array<string> terrs = s.All(TERR);
		foreach (string tid : terrs)
		{
			DZS_Json td = DZS_Json.Obj();
			Str(td, "file", s.Field(tid, "file"));
			Str(td, "color", s.Field(tid, "color"));
			DZS_Json tb = DZS_SpawnsModel.Block(s.BlockId(tid, "tr-"), "territory", null, "", td);
			s.Attach(tb, tid, DZS_EntityExts.SLOT);
			blocks.Add(tb);
		}
		array<string> zones = s.All(ZONE);
		foreach (string zid : zones)
		{
			DZS_Json zd = ZoneData(s, zid);
			string owner = s.Field(zid, "territory");
			DZS_Json zb;
			if (owner != "")
				zb = DZS_SpawnsModel.Block(s.BlockId(zid, "tz-"), "territoryZone", null, s.BlockId(owner, "tr-"), zd);
			else
			{
				DZS_Json par = DZS_Json.Obj();
				Str(par, "file", s.Field(zid, "file"));
				Str(par, "color", s.Field(zid, "color"));
				zb = DZS_SpawnsModel.Block(s.BlockId(zid, "tz-"), "territoryZone", par, "", zd);
			}
			s.Attach(zb, zid, DZS_EntityExts.SLOT);
			blocks.Add(zb);
		}
		array<string> chs = s.All(CHANGE);
		foreach (string cid : chs)
		{
			string file = s.Field(cid, "file");
			string name = s.Field(cid, "name");
			string bx = s.Field(cid, "bx");
			string bz = s.Field(cid, "bz");
			if (s.Field(cid, "gone") == "1")
			{
				DZS_Json rc = DZS_Json.Obj();
				Str(rc, "op", "remove");
				Str(rc, "block", "territoryZone");
				DZS_Json rk = ZoneKey(file, name, bx, bz);
				rc.Set("key", rk);
				s.Attach(rc, cid, DZS_EntityExts.ChangeSlot(rc));
				changes.Add(rc);
				continue;
			}
			int c0 = changes.Count();
			DZS_Json k1 = ZoneKey(file, name, bx, bz);
			SetChange(changes, k1, "x", bx, s.Field(cid, "x"));
			DZS_Json k2 = ZoneKey(file, name, bx, bz);
			SetChange(changes, k2, "z", bz, s.Field(cid, "z"));
			DZS_Json k3 = ZoneKey(file, name, bx, bz);
			SetChange(changes, k3, "r", s.Field(cid, "br"), s.Field(cid, "r"));
			DZS_Json k4 = ZoneKey(file, name, bx, bz);
			SetChange(changes, k4, "dmin", s.Field(cid, "bdmin"), s.Field(cid, "dmin"));
			DZS_Json k5 = ZoneKey(file, name, bx, bz);
			SetChange(changes, k5, "dmax", s.Field(cid, "bdmax"), s.Field(cid, "dmax"));
			for (int ci = c0; ci < changes.Count(); ci++)
			{
				DZS_Json made = changes.At(ci);
				s.Attach(made, cid, DZS_EntityExts.ChangeSlot(made));
			}
		}
		array<string> nominals = s.All("territories:nominal");
		foreach (string nid : nominals)
		{
			DZS_Json nc = DZS_Json.Obj();
			Str(nc, "op", "set");
			Str(nc, "block", "event");
			DZS_Json nk = DZS_Json.Obj();
			Str(nk, "name", s.Field(nid, "event"));
			nc.Set("key", nk);
			Str(nc, "field", "nominal");
			string nf = s.Field(nid, "from");
			if (nf != "")
				Num(nc, "from", nf);
			Num(nc, "to", s.Field(nid, "to"));
			s.Attach(nc, nid, DZS_EntityExts.ChangeSlot(nc));
			changes.Add(nc);
		}
		if (blocks.Count() == 0 && changes.Count() == 0)
			return null;
		DZS_Json r = DZS_Json.Obj();
		r.Set("blocks", blocks);
		r.Set("changes", changes);
		return r;
	}

	static void Restore(DZS_OpBuilder b, DZS_Json frag)
	{
		Read(DZS_LayerSrc.Into(b), frag);
	}

	static void Read(DZS_LayerSrc s, DZS_Json frag)
	{
		if (!frag || !frag.IsObj())
			return;
		map<string, string> terrIds = new map<string, string>();
		DZS_Json blocks = frag.Get("blocks");
		if (blocks && blocks.IsArr())
		{
			for (int i = 0; i < blocks.Count(); i++)
			{
				DZS_Json bl = blocks.At(i);
				if (bl.GetStr("kind") != "territory")
					continue;
				DZS_Json td = bl.Get("data");
				map<string, string> tf = new map<string, string>();
				tf.Set("file", td.GetStr("file"));
				tf.Set("color", td.GetStr("color"));
				s.TakeExts(tf, DZS_EntityExts.SLOT, bl);
				string tid = s.Add(TERR, tf, bl.GetStr("id"), "tr-");
				terrIds.Set(bl.GetStr("id"), tid);
			}
			for (int k = 0; k < blocks.Count(); k++)
			{
				DZS_Json zb = blocks.At(k);
				if (zb.GetStr("kind") != "territoryZone")
					continue;
				DZS_Json zd = zb.Get("data");
				map<string, string> zf = new map<string, string>();
				array<string> keys = {"name", "smin", "smax", "dmin", "dmax", "x", "z", "r"};
				foreach (string key : keys)
				{
					DZS_Json v = zd.Get(key);
					if (v)
						zf.Set(key, v.m_Str);
				}
				DZS_Json par = zb.Get("parent");
				if (par && par.IsStr())
					zf.Set("territory", terrIds.Get(par.m_Str));
				else if (par && par.IsObj())
				{
					zf.Set("file", par.GetStr("file"));
					zf.Set("color", par.GetStr("color"));
				}
				s.TakeExts(zf, DZS_EntityExts.SLOT, zb);
				s.Add(ZONE, zf, zb.GetStr("id"), "tz-");
			}
		}
		DZS_Json changes = frag.Get("changes");
		if (!changes || !changes.IsArr())
			return;
		map<string, ref map<string, string>> by = new map<string, ref map<string, string>>();
		array<string> order = new array<string>();
		for (int c = 0; c < changes.Count(); c++)
		{
			DZS_Json ch = changes.At(c);
			DZS_Json key2 = ch.Get("key");
			if (ch.GetStr("block") == "event")
			{
				map<string, string> nf = new map<string, string>();
				nf.Set("event", key2.GetStr("name"));
				DZS_Json from = ch.Get("from");
				if (from)
					nf.Set("from", from.m_Str);
				nf.Set("to", ch.Get("to").m_Str);
				s.TakeExts(nf, DZS_EntityExts.ChangeSlot(ch), ch);
				s.Add("territories:nominal", nf);
				continue;
			}
			string id = key2.GetStr("file") + ":" + key2.GetStr("name") + ":" + key2.Get("x").m_Str + ":" + key2.Get("z").m_Str;
			map<string, string> f = by.Get(id);
			if (!f)
			{
				f = new map<string, string>();
				f.Set("file", key2.GetStr("file"));
				f.Set("name", key2.GetStr("name"));
				f.Set("bx", key2.Get("x").m_Str);
				f.Set("bz", key2.Get("z").m_Str);
				by.Set(id, f);
				order.Insert(id);
			}
			s.TakeExts(f, DZS_EntityExts.ChangeSlot(ch), ch);
			if (ch.GetStr("op") == "remove")
			{
				f.Set("gone", "1");
				continue;
			}
			string field = ch.GetStr("field");
			f.Set(field, ch.Get("to").m_Str);
			DZS_Json was = ch.Get("from");
			if (was && field != "x" && field != "z")
				f.Set("b" + field, was.m_Str);
		}
		foreach (string oid : order)
		{
			map<string, string> ff = by.Get(oid);
			s.Add(CHANGE, ff);
		}
	}
}

class DZS_TerrSection : DZS_ProjectSection
{
	override string Name() { return DZS_TerrModel.PLUGIN; }

	override DZS_Json Fragment(DZS_Instance inst)
	{
		return DZS_TerrModel.Fragment(inst);
	}
}

// Reads a base over several frames: its events and animals, then the zones of every file they use.
class DZS_TerrLoad : Managed
{
	string m_Dir;
	protected ref DZS_TerrBase m_Base = new DZS_TerrBase();
	protected ref DZS_PatchFiles m_Files;
	protected ref array<string> m_Todo = new array<string>();
	protected ref DZS_PatchFileRead m_Read;
	protected bool m_Kinds;
	// the files with zones, and where the one being taken over stands: file, territory, zone
	protected ref array<string> m_ZoneFiles = new array<string>();
	protected int m_File;
	protected int m_Terr;
	protected int m_Zone;
	int m_Frames;
	float m_Slowest;

	void DZS_TerrLoad(string dir)
	{
		m_Dir = dir;
		m_Base.m_Dir = dir;
		m_Files = new DZS_PatchFiles(dir);
		if (dir == "")
			return;
		// a folder projects were applied to shows its originals, as the patcher reads them
		m_Files.m_Over.Copy(DZS_ApplyStore.Originals(dir));
		m_Todo.Insert("db/events.xml");
		m_Todo.Insert("cfgenvironment.xml");
	}

	// One slice of about 'ms'; the base when it is read, else null.
	DZS_TerrBase Step(float ms)
	{
		int t0 = TickCount(0);
		m_Frames++;
		bool done = m_Dir == "";
		while (!done)
		{
			done = Piece(t0, ms);
			if (DZS_Job.Over(t0, ms))
				break;
		}
		m_Slowest = Math.Max(m_Slowest, (TickCount(0) - t0) / 10000.0);
		if (done)
			return m_Base;
		return null;
	}

	// The next piece of work; true when nothing is left.
	protected bool Piece(int t0, float ms)
	{
		if (m_Read)
		{
			if (m_Files.StepRead(m_Read, t0, ms))
				m_Read = null;
			return false;
		}
		if (m_Todo.Count() > 0)
		{
			m_Read = m_Files.BeginRead(m_Todo[0]);
			m_Todo.RemoveOrdered(0);
			return false;
		}
		if (!m_Kinds)
		{
			m_Kinds = true;
			m_Base.ReadKinds(m_Files);
			foreach (string kid, DZS_TerrKind k : m_Base.m_Kinds)
			{
				if (m_ZoneFiles.Find(k.m_File) < 0)
					m_ZoneFiles.Insert(k.m_File);
			}
			m_Todo.Copy(m_ZoneFiles);
			return false;
		}
		if (m_File >= m_ZoneFiles.Count())
			return true;
		if (Zones(m_ZoneFiles[m_File], t0, ms))
		{
			m_File++;
			m_Terr = 0;
			m_Zone = 0;
		}
		return false;
	}

	// Takes over zones of a file until the time is used up; true when the file is through.
	protected bool Zones(string file, int t0, float ms)
	{
		DZS_PatchFile f = m_Files.Get(file);
		if (!f.Ok())
			return true;
		array<ref DZS_XmlNode> terrs = f.m_Xml.m_Root.m_Children;
		while (m_Terr < terrs.Count())
		{
			DZS_XmlNode terr = terrs[m_Terr];
			if (terr.m_Name == "territory")
			{
				string color = terr.Get("color");
				while (m_Zone < terr.m_Children.Count())
				{
					DZS_XmlNode z = terr.m_Children[m_Zone];
					m_Zone++;
					if (z.m_Name == "zone")
						m_Base.AddZone(file, color, z);
					if (DZS_Job.Over(t0, ms))
						return false;
				}
			}
			m_Terr++;
			m_Zone = 0;
		}
		return true;
	}
}

// The base's kinds and zones: cfgenvironment.xml (herd and ambient types with their files), the registered env
// files, db/events.xml (classes and counts of Animal*/Ambient*/Infected* events).
class DZS_TerrBase : Managed
{
	string m_Dir;
	ref map<string, ref DZS_TerrKind> m_Kinds = new map<string, ref DZS_TerrKind>();
	ref array<ref DZS_TerrZone> m_Zones = new array<ref DZS_TerrZone>();

	// The herds, ambient animals and infected of the base, without their zones.
	void ReadKinds(DZS_PatchFiles files)
	{
		DZS_PatchFile ev = files.Get("db/events.xml");
		map<string, ref array<string>> classes = new map<string, ref array<string>>();
		map<string, string> nominals = new map<string, string>();
		if (ev.Ok())
		{
			foreach (DZS_XmlNode e : ev.m_Xml.m_Root.m_Children)
			{
				if (e.m_Name != "event")
					continue;
				string en = e.Get("name");
				array<string> cl = new array<string>();
				foreach (DZS_XmlNode c : e.m_Children)
				{
					if (c.m_Name == "nominal")
						nominals.Set(en, ev.Text(c));
					if (c.m_Name != "children")
						continue;
					foreach (DZS_XmlNode k : c.m_Children)
					{
						if (k.m_Name == "child")
							cl.Insert(k.Get("type"));
					}
				}
				classes.Set(en, cl);
			}
		}
		DZS_PatchFile env = files.Get("cfgenvironment.xml");
		map<string, string> fileOf = new map<string, string>();
		if (env.Ok())
		{
			foreach (DZS_XmlNode t0 : env.m_Xml.m_Root.m_Children)
			{
				if (t0.m_Name != "territories")
					continue;
				foreach (DZS_XmlNode t : t0.m_Children)
				{
					if (t.m_Name == "file")
					{
						string path = DZS_PKind.EnvFile(t.Get("path"));
						if (path != "")
						{
							string base = path.Substring(4, path.Length() - 8);
							fileOf.Set(base, path);
						}
					}
				}
				foreach (DZS_XmlNode tt : t0.m_Children)
				{
					if (tt.m_Name != "territory")
						continue;
					string tname = tt.Get("name");
					string usable = "";
					foreach (DZS_XmlNode u : tt.m_Children)
					{
						if (u.m_Name == "file")
							usable = DZS_PatchText.Lower(u.Get("usable"));
					}
					string tfile = "";
					fileOf.Find(usable, tfile);
					if (tfile == "" || tname == "ZombieTest")
						continue;
					DZS_TerrKind hk = new DZS_TerrKind();
					string evName = tname;
					if (tt.Get("type") == "Herd")
					{
						hk.m_Id = "herd:" + tname;
						evName = "Animal" + tname;
					}
					else
						hk.m_Id = "ambient:" + tname;
					hk.m_Label = tname;
					hk.m_Event = evName;
					hk.m_File = tfile;
					array<string> hc = classes.Get(evName);
					if (hc)
						hk.m_Classes.Copy(hc);
					string hn;
					if (nominals.Find(evName, hn))
					{
						hk.m_Nominal = hn;
						hk.m_BaseNominal = hn;
					}
					m_Kinds.Set(hk.m_Id, hk);
				}
			}
		}
		foreach (string en2, array<string> cls : classes)
		{
			if (en2.IndexOf("Infected") != 0)
				continue;
			DZS_TerrKind ik = new DZS_TerrKind();
			ik.m_Id = "infected:" + en2;
			ik.m_Label = en2;
			ik.m_Event = en2;
			ik.m_File = ZOMBIES_FILE();
			ik.m_Classes.Copy(cls);
			m_Kinds.Set(ik.m_Id, ik);
		}
	}

	void AddZone(string file, string color, DZS_XmlNode z)
	{
		DZS_TerrZone tz = new DZS_TerrZone();
		tz.m_File = file;
		tz.m_Color = color;
		tz.m_Name = z.Get("name");
		tz.m_BX = z.Get("x");
		tz.m_BZ = z.Get("z");
		tz.m_BR = z.Get("r");
		tz.m_BDmin = z.Get("dmin");
		tz.m_BDmax = z.Get("dmax");
		tz.m_Smin = z.Get("smin");
		tz.m_Smax = z.Get("smax");
		tz.m_Dmin = tz.m_BDmin;
		tz.m_Dmax = tz.m_BDmax;
		tz.m_X = tz.m_BX.ToFloat();
		tz.m_Z = tz.m_BZ.ToFloat();
		tz.m_R = tz.m_BR.ToFloat();
		tz.m_Kind = KindOfZone(file, tz.m_Name);
		if (tz.m_Kind == "infected:" + tz.m_Name)
		{
			DZS_TerrKind owner = m_Kinds.Get(tz.m_Kind);
			if (owner && owner.m_Color == "")
				owner.m_Color = color;
		}
		m_Zones.Insert(tz);
	}

	static string ZOMBIES_FILE()
	{
		return DZS_TerrModel.ZOMBIES;
	}

	// The kind a zone belongs to: infected zones by their name, the others by their file's herd or ambient type.
	string KindOfZone(string file, string name)
	{
		if (file == DZS_TerrModel.ZOMBIES)
			return "infected:" + name;
		foreach (string id, DZS_TerrKind k : m_Kinds)
		{
			if (k.m_File == file && id.IndexOf("infected:") != 0)
				return id;
		}
		return "";
	}

	// The kind whose event has this class as a child, "" when none (for placing an animal or an infected).
	string KindOfClass(string cls)
	{
		string low = DZS_PatchText.Lower(cls);
		foreach (string id, DZS_TerrKind k : m_Kinds)
		{
			foreach (string c : k.m_Classes)
			{
				if (DZS_PatchText.Lower(c) == low)
					return id;
			}
		}
		return "";
	}

	void Effective(DZS_Instance inst, array<ref DZS_TerrZone> zones, map<string, ref DZS_TerrKind> kinds)
	{
		zones.Clear();
		kinds.Clear();
		foreach (string kid, DZS_TerrKind bk : m_Kinds)
		{
			DZS_TerrKind ck = new DZS_TerrKind();
			ck.m_Id = bk.m_Id;
			ck.m_Label = bk.m_Label;
			ck.m_Event = bk.m_Event;
			ck.m_File = bk.m_File;
			ck.m_Color = bk.m_Color;
			ck.m_Classes.Copy(bk.m_Classes);
			ck.m_Nominal = bk.m_Nominal;
			ck.m_BaseNominal = bk.m_BaseNominal;
			kinds.Set(kid, ck);
		}
		array<string> noms = DZS_TerrModel.Of(inst, "territories:nominal");
		foreach (string nid : noms)
		{
			string nev = DZS_TerrModel.Field(inst, nid, "event");
			foreach (string kid2, DZS_TerrKind k2 : kinds)
			{
				if (k2.m_Event == nev)
					k2.m_Nominal = DZS_TerrModel.Field(inst, nid, "to");
			}
		}
		map<string, string> touched = new map<string, string>();
		array<string> chs = DZS_TerrModel.Of(inst, DZS_TerrModel.CHANGE);
		foreach (string cid : chs)
		{
			string tk = DZS_TerrModel.Field(inst, cid, "file") + ":" + DZS_TerrModel.Field(inst, cid, "name") + ":" + DZS_TerrModel.Field(inst, cid, "bx") + ":" + DZS_TerrModel.Field(inst, cid, "bz");
			touched.Set(tk, cid);
		}
		foreach (DZS_TerrZone bz : m_Zones)
		{
			DZS_TerrZone z = new DZS_TerrZone();
			z.m_File = bz.m_File;
			z.m_Color = bz.m_Color;
			z.m_Name = bz.m_Name;
			z.m_Kind = bz.m_Kind;
			z.m_BX = bz.m_BX;
			z.m_BZ = bz.m_BZ;
			z.m_BR = bz.m_BR;
			z.m_BDmin = bz.m_BDmin;
			z.m_BDmax = bz.m_BDmax;
			z.m_Smin = bz.m_Smin;
			z.m_Smax = bz.m_Smax;
			z.m_X = bz.m_X;
			z.m_Z = bz.m_Z;
			z.m_R = bz.m_R;
			z.m_Dmin = bz.m_Dmin;
			z.m_Dmax = bz.m_Dmax;
			string cid2 = "";
			if (touched.Find(bz.m_File + ":" + bz.m_Name + ":" + bz.m_BX + ":" + bz.m_BZ, cid2))
			{
				z.m_Elem = cid2;
				z.m_Changed = true;
				if (DZS_TerrModel.Field(inst, cid2, "gone") == "1")
					z.m_Gone = true;
				string v;
				v = DZS_TerrModel.Field(inst, cid2, "x");
				if (v != "")
					z.m_X = v.ToFloat();
				v = DZS_TerrModel.Field(inst, cid2, "z");
				if (v != "")
					z.m_Z = v.ToFloat();
				v = DZS_TerrModel.Field(inst, cid2, "r");
				if (v != "")
					z.m_R = v.ToFloat();
				v = DZS_TerrModel.Field(inst, cid2, "dmin");
				if (v != "")
					z.m_Dmin = v;
				v = DZS_TerrModel.Field(inst, cid2, "dmax");
				if (v != "")
					z.m_Dmax = v;
			}
			zones.Insert(z);
		}
		map<string, string> terrFile = new map<string, string>();
		array<string> terrs = DZS_TerrModel.Of(inst, DZS_TerrModel.TERR);
		foreach (string tid : terrs)
			terrFile.Set(tid, DZS_TerrModel.Field(inst, tid, "file"));
		array<string> own = DZS_TerrModel.Of(inst, DZS_TerrModel.ZONE);
		foreach (string zid : own)
		{
			DZS_TerrZone o = new DZS_TerrZone();
			o.m_Own = true;
			o.m_Elem = zid;
			o.m_Name = DZS_TerrModel.Field(inst, zid, "name");
			string owner = DZS_TerrModel.Field(inst, zid, "territory");
			if (owner != "")
				o.m_File = terrFile.Get(owner);
			else
				o.m_File = DZS_TerrModel.Field(inst, zid, "file");
			o.m_Color = DZS_TerrModel.Field(inst, zid, "color");
			o.m_X = DZS_TerrModel.Field(inst, zid, "x").ToFloat();
			o.m_Z = DZS_TerrModel.Field(inst, zid, "z").ToFloat();
			o.m_R = DZS_TerrModel.Field(inst, zid, "r").ToFloat();
			o.m_Dmin = DZS_TerrModel.Field(inst, zid, "dmin");
			o.m_Dmax = DZS_TerrModel.Field(inst, zid, "dmax");
			o.m_Kind = KindOfZone(o.m_File, o.m_Name);
			zones.Insert(o);
		}
		Kept(inst, zones);
	}

	protected void Kept(DZS_Instance inst, array<ref DZS_TerrZone> zones)
	{
		DZS_Json kept = DZS_KeptBlocks.From(inst);
		array<ref DZS_Json> kch = DZS_KeptBlocks.Entries(kept, "changes", "territoryZone");
		foreach (DZS_Json kc : kch)
		{
			DZS_Json key = kc.Get("key");
			string kx = DZS_KeptBlocks.Num(key, "x");
			string kz = DZS_KeptBlocks.Num(key, "z");
			if (kx == "" || kz == "")
				continue;
			foreach (DZS_TerrZone bz : zones)
			{
				if (bz.m_Own || bz.m_File != key.GetStr("file") || bz.m_Name != key.GetStr("name") || Math.AbsFloat(bz.m_BX.ToFloat() - kx.ToFloat()) > 0.5 || Math.AbsFloat(bz.m_BZ.ToFloat() - kz.ToFloat()) > 0.5)
					continue;
				bz.m_Kept = true;
				bz.m_Changed = true;
				string field = kc.GetStr("field");
				string to = DZS_KeptBlocks.Num(kc, "to");
				if (kc.GetStr("op") == "remove")
					bz.m_Gone = true;
				else if (to == "")
					continue;
				else if (field == "x")
					bz.m_X = to.ToFloat();
				else if (field == "z")
					bz.m_Z = to.ToFloat();
				else if (field == "r")
					bz.m_R = to.ToFloat();
				else if (field == "dmin")
					bz.m_Dmin = to;
				else if (field == "dmax")
					bz.m_Dmax = to;
			}
		}
		map<string, string> terrFiles = new map<string, string>();
		array<ref DZS_Json> ktr = DZS_KeptBlocks.Entries(kept, "blocks", "territory");
		foreach (DZS_Json kt : ktr)
		{
			DZS_Json td = kt.Get("data");
			if (td && td.IsObj())
				terrFiles.Set(kt.GetStr("id"), td.GetStr("file"));
		}
		array<ref DZS_Json> kbl = DZS_KeptBlocks.Entries(kept, "blocks", "territoryZone");
		foreach (DZS_Json kb : kbl)
		{
			DZS_Json d = kb.Get("data");
			string x = DZS_KeptBlocks.Num(d, "x");
			string z = DZS_KeptBlocks.Num(d, "z");
			if (x == "" || z == "")
				continue;
			DZS_TerrZone k = new DZS_TerrZone();
			k.m_Own = true;
			k.m_Kept = true;
			k.m_Elem = kb.GetStr("id");
			k.m_Name = d.GetStr("name");
			DZS_Json par = kb.Get("parent");
			if (par && par.IsObj())
			{
				k.m_File = par.GetStr("file");
				k.m_Color = par.GetStr("color");
			}
			else if (par && par.IsStr())
				k.m_File = terrFiles.Get(par.m_Str);
			k.m_X = x.ToFloat();
			k.m_Z = z.ToFloat();
			k.m_R = DZS_KeptBlocks.Num(d, "r").ToFloat();
			k.m_Dmin = DZS_KeptBlocks.Num(d, "dmin");
			k.m_Dmax = DZS_KeptBlocks.Num(d, "dmax");
			k.m_Kind = KindOfZone(k.m_File, k.m_Name);
			zones.Insert(k);
		}
	}
}
