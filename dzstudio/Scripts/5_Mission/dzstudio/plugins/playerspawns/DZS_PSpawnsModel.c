// The Player spawns layer's state: own groups, own points (in an own group, a group of the base or no group), base
// points moved or removed, and base groups removed. Kept as elements (undo, collab), saved as a building-block
// fragment {blocks, changes} in project.plugins.pspawns, which DZS_ProjectV2 takes as it is.
class DZS_PSpawnsModel
{
	static const string PLUGIN = "pspawns";
	static const string GROUP = "pspawns:group";
	static const string POINT = "pspawns:point";
	static const string GONE = "pspawns:gone";
	static const string OP = "pspawns:edit";
	static const string PREFIX = "ps-";

	static array<string> Of(DZS_Instance inst, string kind)
	{
		return DZS_SpawnsModel.Of(inst, kind);
	}

	static string Field(DZS_Instance inst, string id, string key)
	{
		return DZS_SpawnsModel.Field(inst, id, key);
	}

	// section:group:bx:bz of a base point's element
	static string BaseKey(DZS_Instance inst, string id)
	{
		string k = Field(inst, id, "section") + ":" + Field(inst, id, "group");
		return k + ":" + Field(inst, id, "bx") + ":" + Field(inst, id, "bz");
	}

	static string OwnGroup(DZS_Instance inst, string section, string name)
	{
		return OwnGroupIn(DZS_LayerSrc.Of(inst), section, name);
	}

	static string OwnGroupIn(DZS_LayerSrc s, string section, string name)
	{
		array<string> gs = s.All(GROUP);
		foreach (string id : gs)
		{
			if (s.Field(id, "section") == section && s.Field(id, "name") == name)
				return id;
		}
		return "";
	}

	// ---- to building blocks ----

	static DZS_Json XZ(string x, string z)
	{
		DZS_Json p = DZS_Json.Obj();
		DZS_SpawnsModel.Num(p, "x", x);
		DZS_SpawnsModel.Num(p, "z", z);
		return p;
	}

	static DZS_Json Fragment(DZS_Instance inst)
	{
		return Build(DZS_LayerSrc.Of(inst));
	}

	static DZS_Json Build(DZS_LayerSrc s)
	{
		DZS_Json blocks = DZS_Json.Arr();
		DZS_Json changes = DZS_Json.Arr();
		array<string> gs = s.All(GROUP);
		foreach (string gid : gs)
		{
			DZS_Json gd = DZS_Json.Obj();
			DZS_Json nj = DZS_Json.Str(s.Field(gid, "name"));
			gd.Set("name", nj);
			string lifetime = s.Field(gid, "lifetime");
			if (lifetime != "")
				DZS_SpawnsModel.Num(gd, "lifetime", lifetime);
			string counter = s.Field(gid, "counter");
			if (counter != "")
				DZS_SpawnsModel.Num(gd, "counter", counter);
			DZS_Json gpar = DZS_Json.Obj();
			DZS_Json gsj = DZS_Json.Str(s.Field(gid, "section"));
			gpar.Set("section", gsj);
			DZS_Json gb = DZS_SpawnsModel.Block(s.BlockId(gid, PREFIX), "playerSpawnGroup", gpar, "", gd);
			s.Attach(gb, gid, DZS_EntityExts.SLOT);
			blocks.Add(gb);
		}
		array<string> pts = s.All(POINT);
		foreach (string pid : pts)
		{
			string section = s.Field(pid, "section");
			string group = s.Field(pid, "group");
			string kind = "playerSpawnPosition";
			if (group == "")
				kind = "playerSpawnLoose";
			if (s.Field(pid, "origin") == "base")
			{
				DZS_Json key = DZS_Json.Obj();
				DZS_Json ks = DZS_Json.Str(section);
				key.Set("section", ks);
				if (group != "")
				{
					DZS_Json kg = DZS_Json.Str(group);
					key.Set("group", kg);
				}
				DZS_SpawnsModel.Num(key, "x", s.Field(pid, "bx"));
				DZS_SpawnsModel.Num(key, "z", s.Field(pid, "bz"));
				DZS_Json ch = DZS_Json.Obj();
				string op = "set";
				if (s.Field(pid, "gone") == "1")
					op = "remove";
				DZS_Json opj = DZS_Json.Str(op);
				ch.Set("op", opj);
				DZS_Json blk = DZS_Json.Str(kind);
				ch.Set("block", blk);
				ch.Set("key", key);
				if (op == "set")
				{
					DZS_Json fj = DZS_Json.Str("pos");
					ch.Set("field", fj);
					if (s.Field(pid, "fx") != "")
					{
						DZS_Json was = XZ(s.Field(pid, "fx"), s.Field(pid, "fz"));
						ch.Set("from", was);
					}
					DZS_Json now = XZ(s.Field(pid, "x"), s.Field(pid, "z"));
					ch.Set("to", now);
				}
				s.Attach(ch, pid, DZS_EntityExts.ChangeSlot(ch));
				changes.Add(ch);
				continue;
			}
			DZS_Json pd = XZ(s.Field(pid, "x"), s.Field(pid, "z"));
			string own = "";
			if (group != "")
				own = OwnGroupIn(s, section, group);
			DZS_Json pb;
			if (own != "")
				pb = DZS_SpawnsModel.Block(s.BlockId(pid, PREFIX), kind, null, s.BlockId(own, PREFIX), pd);
			else
			{
				DZS_Json par = DZS_Json.Obj();
				DZS_Json ps = DZS_Json.Str(section);
				par.Set("section", ps);
				if (group != "")
				{
					DZS_Json pg = DZS_Json.Str(group);
					par.Set("group", pg);
				}
				pb = DZS_SpawnsModel.Block(s.BlockId(pid, PREFIX), kind, par, "", pd);
			}
			s.Attach(pb, pid, DZS_EntityExts.SLOT);
			blocks.Add(pb);
		}
		array<string> gones = s.All(GONE);
		foreach (string rid : gones)
		{
			DZS_Json rk = DZS_Json.Obj();
			DZS_Json rs = DZS_Json.Str(s.Field(rid, "section"));
			rk.Set("section", rs);
			DZS_Json rn = DZS_Json.Str(s.Field(rid, "name"));
			rk.Set("name", rn);
			DZS_Json rc = DZS_Json.Obj();
			DZS_Json rop = DZS_Json.Str("remove");
			rc.Set("op", rop);
			DZS_Json rb = DZS_Json.Str("playerSpawnGroup");
			rc.Set("block", rb);
			rc.Set("key", rk);
			s.Attach(rc, rid, DZS_EntityExts.ChangeSlot(rc));
			changes.Add(rc);
		}
		if (blocks.Count() == 0 && changes.Count() == 0)
			return null;
		DZS_Json r = DZS_Json.Obj();
		r.Set("blocks", blocks);
		r.Set("changes", changes);
		return r;
	}

	// ---- from building blocks (opening a project) ----

	static void Restore(DZS_OpBuilder b, DZS_Json frag)
	{
		Read(DZS_LayerSrc.Into(b), frag);
	}

	static void Read(DZS_LayerSrc s, DZS_Json frag)
	{
		if (!frag || !frag.IsObj())
			return;
		DZS_Json blocks = frag.Get("blocks");
		DZS_Json changes = frag.Get("changes");
		map<string, string> grpSection = new map<string, string>();
		map<string, string> grpName = new map<string, string>();
		if (blocks && blocks.IsArr())
		{
			for (int i = 0; i < blocks.Count(); i++)
			{
				DZS_Json gb = blocks.At(i);
				if (gb.GetStr("kind") != "playerSpawnGroup")
					continue;
				DZS_Json gd = gb.Get("data");
				DZS_Json gpar = gb.Get("parent");
				if (!gd || !gd.IsObj() || !gpar || !gpar.IsObj())
					continue;
				map<string, string> gf = new map<string, string>();
				gf.Set("section", gpar.GetStr("section"));
				gf.Set("name", gd.GetStr("name"));
				gf.Set("lifetime", NumOf(gd, "lifetime"));
				gf.Set("counter", NumOf(gd, "counter"));
				s.TakeExts(gf, DZS_EntityExts.SLOT, gb);
				s.Add(GROUP, gf, gb.GetStr("id"), PREFIX);
				grpSection.Set(gb.GetStr("id"), gpar.GetStr("section"));
				grpName.Set(gb.GetStr("id"), gd.GetStr("name"));
			}
			for (int k = 0; k < blocks.Count(); k++)
			{
				DZS_Json pb = blocks.At(k);
				string kind = pb.GetStr("kind");
				if (kind != "playerSpawnPosition" && kind != "playerSpawnLoose")
					continue;
				DZS_Json pd = pb.Get("data");
				DZS_Json par = pb.Get("parent");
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
					if (kind == "playerSpawnPosition")
						group = par.GetStr("group");
				}
				map<string, string> pf = new map<string, string>();
				pf.Set("section", section);
				pf.Set("group", group);
				pf.Set("origin", "own");
				pf.Set("x", NumOf(pd, "x"));
				pf.Set("z", NumOf(pd, "z"));
				s.TakeExts(pf, DZS_EntityExts.SLOT, pb);
				s.Add(POINT, pf, pb.GetStr("id"), PREFIX);
			}
		}
		if (!changes || !changes.IsArr())
			return;
		for (int c = 0; c < changes.Count(); c++)
		{
			DZS_Json ch = changes.At(c);
			string blk = ch.GetStr("block");
			DZS_Json key = ch.Get("key");
			if (!key || !key.IsObj())
				continue;
			if (blk == "playerSpawnGroup")
			{
				map<string, string> rf = new map<string, string>();
				rf.Set("section", key.GetStr("section"));
				rf.Set("name", key.GetStr("name"));
				s.TakeExts(rf, DZS_EntityExts.ChangeSlot(ch), ch);
				s.Add(GONE, rf);
				continue;
			}
			if (blk != "playerSpawnPosition" && blk != "playerSpawnLoose")
				continue;
			map<string, string> bf = new map<string, string>();
			bf.Set("section", key.GetStr("section"));
			string cgroup = "";
			if (blk == "playerSpawnPosition")
				cgroup = key.GetStr("group");
			bf.Set("group", cgroup);
			bf.Set("origin", "base");
			bf.Set("bx", NumOf(key, "x"));
			bf.Set("bz", NumOf(key, "z"));
			if (ch.GetStr("op") == "remove")
			{
				bf.Set("gone", "1");
				bf.Set("x", NumOf(key, "x"));
				bf.Set("z", NumOf(key, "z"));
			}
			else
			{
				DZS_Json to = ch.Get("to");
				DZS_Json from = ch.Get("from");
				bf.Set("x", NumOf(to, "x"));
				bf.Set("z", NumOf(to, "z"));
				bf.Set("fx", NumOf(from, "x"));
				bf.Set("fz", NumOf(from, "z"));
			}
			s.TakeExts(bf, DZS_EntityExts.ChangeSlot(ch), ch);
			s.Add(POINT, bf);
		}
	}

	static string NumOf(DZS_Json o, string key)
	{
		return DZS_SpawnsModel.NumOf(o, key);
	}
}

// project.plugins.pspawns
class DZS_PSpawnsSection : DZS_ProjectSection
{
	override string Name() { return DZS_PSpawnsModel.PLUGIN; }

	override DZS_Json Fragment(DZS_Instance inst)
	{
		return DZS_PSpawnsModel.Fragment(inst);
	}
}
