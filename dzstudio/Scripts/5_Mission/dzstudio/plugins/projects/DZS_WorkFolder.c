// The hidden working folder of a project saved in version 2: the project file holds only building blocks and the
// editor part, so opening builds below $profile:dzstudio\Work what the open path reads — one spawner file per
// spawner group, the loot files of the project's base with the project's loot applied by the patcher, and a project
// file of version 1 composed from the editor part. Saving never writes here, only the project file.
class DZS_WorkResult : Managed
{
	string m_Dir;
	ref array<string> m_Manifest;
	string m_Base;
	// the project's loot entries and rows, with their text in the base
	ref DZS_LootOrigin m_Origin = new DZS_LootOrigin();
	string m_Error;
	// groups whose objects go straight from the parsed project file to the spawner reader (by the group file, which then
	// only marks the group): writing them as text to parse that again took most of a large project's opening
	ref DZS_SrcDoc m_Doc;
	ref map<string, ref DZS_SrcNode> m_Direct = new map<string, ref DZS_SrcNode>();
}

// Loot entries of a project file the loot editor does not take over at opening, so a save carries them over unchanged
// (DZS_KeptBlocks): the ones that do not fit the base (orphaned, refused …) by their index in the file, or every one
// when the base's loot files are not there.
class DZS_LootKeep : Managed
{
	bool m_All;
	ref map<int, bool> m_Blocks = new map<int, bool>();
	ref map<int, bool> m_Changes = new map<int, bool>();

	bool Keeps(bool block, int index)
	{
		if (m_All)
			return true;
		if (block)
			return m_Blocks.Contains(index);
		return m_Changes.Contains(index);
	}
}

class DZS_WorkFolder
{
	static const string ROOT = "$profile:dzstudio\\Work";

	// One folder per project id (a project's backup folder gets its own): '_' doubled, every character a folder name
	// cannot hold as '_' and its byte in hex, so two ids never share a folder.
	static string DirOf(string folder)
	{
		string safe = "";
		string bad = "\\/:*?\"<>|. $";
		for (int i = 0; i < folder.Length(); i++)
		{
			string c = folder.Get(i);
			if (c == "_")
				safe += "__";
			else if (bad.Contains(c))
				safe += "_" + DZS_Json.HexByte(DZS_Utf8.Byte(folder, i));
			else
				safe += c;
		}
		return ROOT + "\\" + safe;
	}

	// Only in the working folder: the file's stem is the block id again on saving (DZS_ProjectV2.StemOf). On a server
	// the file is flat (DZS_PatcherJson.SpawnerPath).
	static string SpawnerPath(string slug, string blockId)
	{
		return "dzstudio/" + slug + "/" + blockId + ".json";
	}

	// The mission folder a base names, "" when it is not on this computer (the vanilla mission not fetched yet, a
	// mission folder that is gone).
	static string BaseDir(string base, string mapKey)
	{
		if (base.IndexOf("mission:") == 0)
		{
			string dir = DZS_PatchApply.MISSIONS + "\\" + base.Substring(8, base.Length() - 8);
			if (DZS_Files.IsFolder(dir))
				return dir;
			return "";
		}
		if (mapKey != "" && DZS_LootVanilla.HaveMission(mapKey))
			return DZS_LootVanilla.MissionDir(mapKey);
		return "";
	}

	// Whether opening needs the base's files: the project has loot blocks or changes.
	static bool NeedsBase(DZS_Json root)
	{
		return HasLoot(root);
	}

	static DZS_Json ProjectOf(DZS_Json root)
	{
		DZS_Json ed = DZS_ProjectFile.EditorOf(root);
		if (!ed)
			return null;
		DZS_Json proj = ed.Get("project");
		if (!proj || !proj.IsObj())
			return null;
		return proj;
	}

	static bool HasLoot(DZS_Json root)
	{
		array<string> lists = {"blocks", "changes"};
		foreach (string ln : lists)
		{
			DZS_Json list = root.Get(ln);
			if (!list || !list.IsArr())
				continue;
			for (int i = 0; i < list.Count(); i++)
			{
				DZS_Json one = list.At(i);
				if (!one.IsObj())
					continue;
				string kind = one.GetStr("kind");
				if (ln == "changes")
					kind = one.GetStr("block");
				if (kind.IndexOf("loot") == 0)
					return true;
			}
		}
		return false;
	}

	static DZS_Json RootOf(array<string> chunks)
	{
		if (!chunks)
			return null;
		DZS_SrcDoc doc = DZS_SrcJson.Parse(chunks);
		if (!doc.m_Root || !doc.m_Root.IsObj())
			return null;
		return doc.m_Root.ToJson();
	}

	static string MapOf(DZS_Json root)
	{
		string mk = root.GetStr("map");
		DZS_Json ed = DZS_ProjectFile.EditorOf(root);
		if (mk == "" && ed && ed.Get("provider"))
			mk = ed.Get("provider").GetStr("map");
		return DZS_Maps.FromFormat(mk);
	}

	static string BaseOf(DZS_Json root)
	{
		DZS_Json ed = DZS_ProjectFile.EditorOf(root);
		string b = "";
		if (ed)
			b = ed.GetStr("base");
		if (b == "")
			b = "vanilla";
		return b;
	}

	// The base the open path uses: the named one, the vanilla mission when a named mission folder is gone (noted in
	// 'issues'); "" when neither is here.
	static string UsableBase(string base, string mapKey, DZS_Issues issues)
	{
		string dir = BaseDir(base, mapKey);
		if (dir != "" || base == "vanilla")
			return dir;
		if (issues)
		{
			string shown = base.Substring(8, base.Length() - 8);
			issues.Add(DZS_Issue.WARNING, "Basis " + shown + " fehlt in dzstudio\\Missions — Vanilla gilt", "Base " + shown + " is missing in dzstudio\\Missions — vanilla applies");
		}
		return BaseDir("vanilla", mapKey);
	}

	// Copies the loot files of a base into the working folder (cfglimitsdefinition.xml from the fetched vanilla state
	// when the base has none; the vanilla mission also as vanilla\). A file projects were applied to counts as its
	// .original. False when mapgroupproto.xml or mapgrouppos.xml is missing there.
	static bool CopyLoot(string baseDir, string mapKey, string work)
	{
		DZS_PatchFiles look = new DZS_PatchFiles(baseDir);
		look.m_Over.Copy(DZS_ApplyStore.Originals(baseDir));
		array<string> names = {DZS_LootFiles.PROTO, DZS_LootFiles.POS, DZS_LootFiles.LIMITS};
		bool ok = true;
		foreach (string rel : names)
		{
			string real = look.Resolve(rel);
			string dst = work + "\\" + rel;
			string alt;
			if (look.m_Over.Find(rel, alt))
			{
				real = "";
				if (alt != "" && DZS_Files.Copy(alt, dst))
					continue;
			}
			if (real != "")
			{
				string src = baseDir + "\\" + real;
				src.Replace("/", "\\");
				if (DZS_Files.Copy(src, dst))
					continue;
			}
			if (rel == DZS_LootFiles.LIMITS)
			{
				string fetched = DZS_LootVanilla.PathOf(mapKey, rel);
				if (FileExist(fetched))
					DZS_Files.Copy(fetched, dst);
				continue;
			}
			ok = false;
		}
		// on the vanilla mission the base is the vanilla state the loot editor compares with
		if (ok && baseDir == BaseDir("vanilla", mapKey))
		{
			DZS_Files.MakeDirs(work + "\\vanilla");
			DZS_Files.Copy(work + "\\" + DZS_LootFiles.PROTO, work + "\\vanilla\\" + DZS_LootFiles.PROTO);
			DZS_Files.Copy(work + "\\" + DZS_LootFiles.LIMITS, work + "\\vanilla\\" + DZS_LootFiles.LIMITS);
		}
		return ok;
	}

	// Builds the working folder of the project file in 'folder' at once (DZS_WorkBuild over several frames). m_Error set
	// when the file is no readable version 2.
	static DZS_WorkResult Build(string folder, array<string> chunks, string loadedMap, DZS_Issues issues)
	{
		DZS_WorkBuild j = new DZS_WorkBuild(folder, chunks, loadedMap, issues);
		j.m_Wait = false;
		DZS_Jobs.RunNow(j);
		return j.m_Result;
	}

	// The spawner file of a group as the editor reads and writes it: the block's objects as they stand (the spawner
	// format's own entries, enableCEPersistency 0 or 1), not the server's form the patcher writes.
	static DZS_Json GroupRoot(DZS_PatchBlock b)
	{
		DZS_Json root = DZS_Json.Obj();
		DZS_Json objs = b.m_Data.Get("objects");
		if (!objs || !objs.IsArr())
			objs = DZS_Json.Arr();
		root.Set("Objects", objs);
		return root;
	}

	// The project file of version 1 for the open path: the editor part with every group's block as its file
	// ('paths': block id -> relative file; a block without a path keeps "<id>.json").
	static array<string> Manifest(DZS_Json root, string mapKey, map<string, string> paths, DZS_LootKeep lootKeep = null)
	{
		string name = "";
		string viewText = "";
		DZS_Json ed = DZS_ProjectFile.EditorOf(root);
		if (ed)
		{
			DZS_Json prov = ed.Get("provider");
			if (prov && prov.IsObj())
				name = prov.GetStr("name");
			DZS_Json view = ed.Get("view");
			if (view && view.IsObj())
				viewText = TextOf(view, 1);
		}
		DZS_Json proj = ProjectOf(root);
		if (!proj)
		{
			proj = DZS_Json.Obj();
			DZS_Json loot = DZS_Json.Obj();
			proj.Set("loot", loot);
		}
		DZS_Json part = PartV1(proj, paths);
		Unlisted(root, part, paths);
		DZS_LayerTake.Put(root, part);
		DZS_KeptBlocks.Put(root, part, lootKeep);
		string projText = TextOf(part, 1);
		return DZS_ProjectFile.Compose(name, mapKey, projText, viewText);
	}

	// Spawner blocks the editor part names no group for (a project file written elsewhere): a group entry each, named
	// after the block.
	protected static void Unlisted(DZS_Json root, DZS_Json part, map<string, string> paths)
	{
		DZS_Json groups = part.Get("groups");
		if (!groups || !groups.IsArr())
		{
			groups = DZS_Json.Arr();
			part.Set("groups", groups);
		}
		array<string> files = new array<string>();
		array<string> colors = new array<string>();
		for (int g = 0; g < groups.Count(); g++)
		{
			DZS_Json ge = groups.At(g);
			if (!ge.IsObj())
				continue;
			files.Insert(ge.GetStr("file"));
			colors.Insert(ge.GetStr("color"));
		}
		DZS_Json blocks = root.Get("blocks");
		if (!blocks || !blocks.IsArr())
			return;
		for (int i = 0; i < blocks.Count(); i++)
		{
			DZS_Json b = blocks.At(i);
			if (!b.IsObj() || b.GetStr("kind") != "spawnerGroup")
				continue;
			string rel;
			if (!paths.Find(b.GetStr("id"), rel) || files.Find(rel) >= 0)
				continue;
			DZS_Json data = b.Get("data");
			string gname = b.GetStr("id");
			int count = 0;
			if (data && data.IsObj())
			{
				if (data.GetStr("name") != "")
					gname = data.GetStr("name");
				DZS_Json objs = data.Get("objects");
				if (objs && objs.IsArr())
					count = objs.Count();
			}
			string color = DZS_Palette.Next(colors);
			colors.Insert(color);
			files.Insert(rel);
			array<ref DZS_PFObject> none = new array<ref DZS_PFObject>();
			string text = DZS_ProjectFile.GroupEntry(rel, gname, color, false, false, count, none, "[]");
			string err;
			DZS_Json entry = DZS_Json.ParseText(text, err);
			if (entry)
				groups.Add(entry);
		}
	}

	// The project part with "block" replaced by "file" and the loot part in the form of version 1.
	static DZS_Json PartV1(DZS_Json proj, map<string, string> paths)
	{
		DZS_Json part = proj.Clone();
		DZS_Json groups = part.Get("groups");
		if (groups && groups.IsArr())
		{
			for (int i = 0; i < groups.Count(); i++)
			{
				DZS_Json g = groups.At(i);
				if (!g.IsObj() || !g.Has("block"))
					continue;
				string id = g.GetStr("block");
				string rel;
				if (!paths.Find(id, rel))
					rel = id + ".json";
				DZS_Json fresh = DZS_Json.Obj();
				for (int k = 0; k < g.m_Keys.Count(); k++)
				{
					string key = g.m_Keys[k];
					if (key == "block")
					{
						DZS_Json fj = DZS_Json.Str(rel);
						fresh.Set("file", fj);
						continue;
					}
					fresh.Set(key, g.Get(key));
				}
				groups.m_Items[i] = fresh;
			}
		}
		DZS_Json loot = part.Get("loot");
		if (!loot || !loot.IsObj())
		{
			loot = DZS_Json.Obj();
			part.Set("loot", loot);
		}
		if (!loot.Has("hidden"))
		{
			DZS_Json h = DZS_Json.Boolean(false);
			loot.Set("hidden", h);
		}
		if (!loot.Has("locked"))
		{
			DZS_Json l = DZS_Json.Boolean(false);
			loot.Set("locked", l);
		}
		DZS_Json none = DZS_Json.Null();
		loot.Set("projectId", none);
		DZS_Json empty = DZS_Json.Arr();
		loot.Set("writtenTypes", empty);
		return part;
	}

	static string TextOf(DZS_Json v, int depth)
	{
		DZS_TextWriter w = new DZS_TextWriter();
		DZS_TextForm.Value(w, v, depth);
		array<string> chunks = w.Finish();
		return DZS_Files.Join(chunks);
	}

	// The loot blocks and changes of a project (the types they name into 'types', own rows into the origin; the index of
	// each in the project into 'blockAt' and 'changeAt').
	static DZS_PatchProject LootPart(DZS_PatchProject pp, array<string> types, DZS_LootOrigin origin, array<int> blockAt = null, array<int> changeAt = null)
	{
		DZS_PatchProject lp = new DZS_PatchProject();
		lp.m_Map = pp.m_Map;
		lp.m_Slug = pp.m_Slug;
		for (int bi = 0; bi < pp.m_Blocks.Count(); bi++)
		{
			DZS_PatchBlock b = pp.m_Blocks[bi];
			if (b.m_Kind.IndexOf("loot") != 0)
				continue;
			lp.m_Blocks.Insert(b);
			if (blockAt)
				blockAt.Insert(bi);
			if (b.m_Kind == "lootType")
				AddType(types, b.m_Data.GetStr("name"));
			else if (b.m_Kind == "lootRow")
				AddRow(origin, b.m_Data);
			else if (b.m_Parent)
				AddType(types, b.m_Parent.GetStr("group"));
		}
		for (int ci = 0; ci < pp.m_Changes.Count(); ci++)
		{
			DZS_PatchChange c = pp.m_Changes[ci];
			if (c.m_Block.IndexOf("loot") != 0)
				continue;
			lp.m_Changes.Insert(c);
			if (changeAt)
				changeAt.Insert(ci);
			if (c.m_Block == "lootType")
				AddType(types, c.m_Key.GetStr("name"));
			else if (c.m_Block != "lootRow")
				AddType(types, c.m_Key.GetStr("group"));
		}
		return lp;
	}

	// The patched loot files into the working folder; changes that do not fit the base are noted in 'issues' and kept
	// ('keep', by the project indices 'blockAt' and 'changeAt' of the run's entries).
	static void WriteLoot(DZS_Patcher p, string dir, DZS_Issues issues, DZS_LootKeep keep = null, array<int> blockAt = null, array<int> changeAt = null)
	{
		foreach (string rel : p.m_OutPaths)
		{
			string low = DZS_PatchText.Lower(rel);
			if (low != DZS_LootFiles.PROTO && low != DZS_LootFiles.POS)
				continue;
			array<string> data = p.m_Out.Get(rel);
			DZS_Files.Write(dir + "\\" + low, data);
		}
		int bad = 0;
		foreach (DZS_PatchEntry e : p.m_Report.m_Entries)
		{
			if (e.m_Status != "invalid" && e.m_Status != "ambiguous" && e.m_Status != "collision" && e.m_Status != "orphaned")
				continue;
			bad++;
			if (!keep)
				continue;
			if (e.m_What == "block" && blockAt && e.m_Index >= 0 && e.m_Index < blockAt.Count())
				keep.m_Blocks.Set(blockAt[e.m_Index], true);
			else if (e.m_What == "change" && changeAt && e.m_Index >= 0 && e.m_Index < changeAt.Count())
				keep.m_Changes.Set(changeAt[e.m_Index], true);
		}
		if (bad > 0)
		{
			string de = bad.ToString() + DZS_Issues.Plural(bad, " Loot-Änderung passt nicht zur Basis und gilt nicht", " Loot-Änderungen passen nicht zur Basis und gelten nicht") + " (bleibt im Projekt)";
			string en = bad.ToString() + DZS_Issues.Plural(bad, " loot change does not fit the base and does not apply", " loot changes do not fit the base and do not apply") + " (kept in the project)";
			issues.Add(DZS_Issue.WARNING, de, en);
		}
	}

	// The text of the project's own loot types in the base's mapgroupproto.xml, read from the base.
	static void OriginsFromBase(string baseDir, map<string, string> originals, string dir, array<string> types, DZS_LootOrigin origin)
	{
		DZS_PatchFiles look = new DZS_PatchFiles(baseDir);
		string protoPath = baseDir + "\\" + look.Resolve(DZS_LootFiles.PROTO);
		string protoAlt;
		if (originals && originals.Find(DZS_LootFiles.PROTO, protoAlt) && protoAlt != "")
			protoPath = protoAlt;
		DZS_LootFiles basis = DZS_LootFiles.ReadBase(protoPath, dir + "\\" + DZS_LootFiles.LIMITS);
		foreach (string t : types)
		{
			string orig = "";
			if (basis.m_Error == "")
				orig = basis.SourceOf(t);
			origin.m_OwnTypes.Insert(t);
			origin.m_Origs.Insert(orig);
		}
	}

	protected static void AddType(array<string> types, string name)
	{
		if (name == "")
			return;
		string low = DZS_PatchText.Lower(name);
		foreach (string t : types)
		{
			if (DZS_PatchText.Lower(t) == low)
				return;
		}
		types.Insert(name);
	}

	// A row as the patcher writes it: the name, the position with six decimals.
	protected static void AddRow(DZS_LootOrigin o, DZS_Json data)
	{
		DZS_PField f = new DZS_PField("@pos", DZS_PField.VEC3, true);
		string err;
		string pos = DZS_PatcherBase.Render(f, data.Get("pos"), err);
		if (err != "")
			return;
		o.m_OwnRows.Set(data.GetStr("name") + "\n" + pos, true);
	}
}

// DZS_WorkFolder.Build over several frames, for opening: the project file read in steps, one spawner group file at a
// time, the patcher run on the base's loot files in steps (DZS_Patcher.Step). Before anything is written it finds out
// whether the project needs its base and the base is not here (m_NeedBase: the caller fetches it and starts again).
class DZS_WorkBuild : DZS_Job
{
	static const int PARSE = 0;
	static const int ROOT = 1;
	static const int CONVERT = 2;
	static const int PROJECT = 3;
	static const int GROUPS = 4;
	static const int LOOT = 5;
	static const int PATCH = 6;
	static const int ORIGIN = 7;
	static const int DONE = 8;

	string m_Folder;
	string m_LoadedMap;
	ref DZS_Issues m_Issues;
	ref DZS_WorkResult m_Result = new DZS_WorkResult();
	// the project file as read (also for the caller: extensions, the base it waits for)
	ref DZS_Json m_Root;
	bool m_NeedBase;
	// stop for a missing base (m_NeedBase) instead of building without its loot
	bool m_Wait = true;
	protected ref array<string> m_Chunks;
	protected ref DZS_SrcJsonSteps m_Parse;
	protected ref DZS_SrcToJsonSteps m_Convert;
	protected int m_Entry;
	protected ref DZS_PatchProject m_Project;
	protected int m_Phase;
	protected int m_At;
	protected string m_Slug;
	protected string m_MapKey;
	protected string m_Dir;
	protected int m_GroupFiles;
	protected ref map<string, string> m_Paths = new map<string, string>();
	protected string m_BaseDir;
	protected ref map<string, string> m_Originals;
	protected ref array<string> m_Types = new array<string>();
	protected ref DZS_LootKeep m_LootKeep = new DZS_LootKeep();
	protected ref array<int> m_LootBlockAt = new array<int>();
	protected ref array<int> m_LootChangeAt = new array<int>();
	protected ref DZS_Patcher m_Run;
	protected ref DZS_JsonWriteSteps m_GroupText;
	// the group being looked at for DZS_WorkResult.m_Direct: its objects in the parsed file, how far they are checked
	protected DZS_SrcNode m_Objs;
	protected int m_ObjAt = -1;
	// ticks per phase, for the log
	protected ref map<int, int> m_Ticks = new map<int, int>();
	protected int m_T0;

	void DZS_WorkBuild(string folder, array<string> chunks, string loadedMap, DZS_Issues issues)
	{
		m_De = "Projekt wird geöffnet";
		m_En = "Opening the project";
		m_Folder = folder;
		m_Chunks = chunks;
		m_LoadedMap = loadedMap;
		m_Issues = issues;
		m_T0 = TickCount(0);
		if (!m_Chunks)
			m_Chunks = new array<string>();
		m_Parse = new DZS_SrcJsonSteps(m_Chunks, 5);
	}

	// Opening may stop here: only the hidden working folder is half made, the next opening makes it again.
	override bool CanCancelNow()
	{
		return true;
	}

	override bool Step(float ms)
	{
		int phase = m_Phase;
		int c0 = TickCount(0);
		bool done = StepPhases(ms);
		int had = 0;
		m_Ticks.Find(phase, had);
		m_Ticks.Set(phase, had + TickCount(0) - c0);
		if (done)
			LogTicks();
		return done;
	}

	// Work per phase (a slice crossing into the next counts to the first).
	protected void LogTicks()
	{
		string line = "work folder: work ms";
		array<string> names = {"parse", "root", "convert", "entries", "groups", "loot", "patch", "origins"};
		for (int i = 0; i < names.Count(); i++)
		{
			int t = 0;
			m_Ticks.Find(i, t);
			line += " " + names[i] + " " + (t / 10000);
		}
		DZS_Log.Info(line + ", " + m_Result.m_Direct.Count() + " group(s) read directly");
	}

	protected bool StepPhases(float ms)
	{
		int t0 = TickCount(0);
		while (m_Phase != DONE)
		{
			if (DZS_Job.Over(t0, ms))
				break;
			if (m_Phase == PARSE)
			{
				SetStep("Projektdatei", "project file");
				float left = ms - (TickCount(0) - t0) / 10000.0;
				if (!m_Parse.Step(Math.Max(left, 0.5)))
				{
					m_Share = 0.2 * m_Parse.Progress();
					break;
				}
				m_Phase = ROOT;
			}
			else if (m_Phase == ROOT)
				TakeRoot();
			else if (m_Phase == CONVERT)
			{
				float cleft = ms - (TickCount(0) - t0) / 10000.0;
				if (!m_Convert.Step(Math.Max(cleft, 0.5)))
				{
					m_Share = 0.2 + 0.05 * m_Convert.Progress();
					break;
				}
				TakeProject();
			}
			else if (m_Phase == PROJECT)
				Entries(t0, ms);
			else if (m_Phase == GROUPS)
			{
				float gleft = ms - (TickCount(0) - t0) / 10000.0;
				if (!OneGroup(Math.Max(gleft, 0.5)))
					break;
			}
			else if (m_Phase == LOOT)
			{
				// copying the base's loot files takes a frame of its own
				if (TickCount(0) - t0 > 10000)
					break;
				PrepareLoot();
			}
			else if (m_Phase == PATCH)
			{
				SetStep("Loot der Basis", "the base's loot");
				float rest = ms - (TickCount(0) - t0) / 10000.0;
				if (!m_Run.Step(Math.Max(rest, 0.5)))
				{
					m_Share = 0.5 + 0.45 * m_Run.Share();
					break;
				}
				WriteLoot();
				m_Phase = ORIGIN;
			}
			else if (m_Phase == ORIGIN)
			{
				Origins();
				m_Phase = DONE;
			}
		}
		if (m_Phase != DONE)
			return false;
		m_Share = 1;
		// after the loot: the entries that do not fit the base stay in the project file's kept part
		if (m_Result.m_Error == "" && !m_NeedBase && m_Root && !m_Result.m_Manifest)
			m_Result.m_Manifest = DZS_WorkFolder.Manifest(m_Root, m_MapKey, m_Paths, m_LootKeep);
		if (m_Result.m_Error == "" && !m_NeedBase)
		{
			DZS_WorkResult res = m_Result;
			DZS_Log.Info("work folder " + res.m_Dir + ": " + m_GroupFiles + " group file(s), base " + res.m_Base + ", " + res.m_Origin.m_OwnTypes.Count() + " own loot type(s), " + res.m_Origin.m_OwnRows.Count() + " own row(s) in " + ((TickCount(0) - m_T0) / 10000) + " ms");
		}
		return true;
	}

	protected void TakeRoot()
	{
		m_Phase = DONE;
		DZS_SrcDoc doc = m_Parse.Result();
		m_Parse = null;
		if (!doc || !doc.m_Root || !doc.m_Root.IsObj())
		{
			m_Result.m_Error = "unreadable";
			return;
		}
		m_Result.m_Doc = doc;
		m_Convert = new DZS_SrcToJsonSteps(doc.m_Root);
		m_Share = 0.2;
		m_Phase = CONVERT;
	}

	protected void TakeProject()
	{
		m_Phase = DONE;
		m_Root = m_Convert.Result();
		m_Convert = null;
		string err;
		m_Project = DZS_PatchProject.HeadOf(m_Root, err);
		if (!m_Project)
		{
			m_Result.m_Error = err;
			return;
		}
		m_Entry = 0;
		m_Phase = PROJECT;
	}

	// The project's blocks and changes, a few per slice (a block's data is copied without its extensions).
	protected void Entries(int t0, float ms)
	{
		DZS_Json blocks = m_Root.Get("blocks");
		DZS_Json changes = m_Root.Get("changes");
		int nb = 0;
		int nc = 0;
		if (blocks && blocks.IsArr())
			nb = blocks.Count();
		if (changes && changes.IsArr())
			nc = changes.Count();
		while (m_Entry < nb + nc)
		{
			if (DZS_Job.Over(t0, ms))
			{
				m_Share = 0.25 + 0.05 * m_Entry / Math.Max(1, nb + nc);
				return;
			}
			if (m_Entry < nb)
				m_Project.AddBlock(blocks.At(m_Entry));
			else
				m_Project.AddChange(changes.At(m_Entry - nb));
			m_Entry++;
		}
		Opened();
	}

	protected void Opened()
	{
		m_Phase = DONE;
		m_MapKey = DZS_WorkFolder.MapOf(m_Root);
		if (DZS_Maps.WorldOf(m_MapKey) == "")
			m_MapKey = m_LoadedMap;
		m_Result.m_Base = DZS_WorkFolder.BaseOf(m_Root);
		if (m_Wait && DZS_WorkFolder.NeedsBase(m_Root) && DZS_WorkFolder.UsableBase(m_Result.m_Base, m_MapKey, null) == "")
		{
			m_NeedBase = true;
			return;
		}
		m_Slug = m_Project.m_Slug;
		if (m_Slug == "")
			m_Slug = "project";
		m_Dir = DZS_WorkFolder.DirOf(m_Folder);
		if (DZS_Files.IsFolder(m_Dir))
			DZS_Files.DeleteTree(m_Dir);
		DZS_Files.MakeDirs(m_Dir);
		m_Result.m_Dir = m_Dir;
		m_At = 0;
		m_Share = 0.3;
		m_Phase = GROUPS;
	}

	// One group's file, its text over several slices (a group of thousands of objects takes hundreds of milliseconds);
	// false while the text is not complete.
	protected bool OneGroup(float ms)
	{
		SetStep("Gruppen", "groups");
		if (!m_GroupText)
		{
			if (m_At >= m_Project.m_Blocks.Count())
			{
				m_Phase = LOOT;
				return true;
			}
			DZS_PatchBlock next = m_Project.m_Blocks[m_At];
			if (next.m_Kind != "spawnerGroup")
			{
				m_At++;
				return true;
			}
			if (m_ObjAt < 0)
			{
				m_Objs = ObjectsOf(m_At, next.m_Id);
				m_ObjAt = 0;
			}
			if (m_Objs)
			{
				if (!StepPlain(ms))
					return false;
				if (m_Objs)
				{
					TakeDirect(next);
					return true;
				}
			}
			m_GroupText = new DZS_JsonWriteSteps(DZS_WorkFolder.GroupRoot(next), true, 2);
		}
		if (!m_GroupText.Step(ms))
			return false;
		array<string> text = m_GroupText.Result();
		m_GroupText = null;
		WriteGroup(m_Project.m_Blocks[m_At], text);
		return true;
	}

	protected string WriteGroup(DZS_PatchBlock b, array<string> text)
	{
		m_At++;
		m_ObjAt = -1;
		m_Objs = null;
		m_Share = 0.3 + 0.2 * m_At / Math.Max(1, m_Project.m_Blocks.Count());
		string rel = DZS_WorkFolder.SpawnerPath(m_Slug, b.m_Id);
		string full = m_Dir + "\\" + rel;
		full.Replace("/", "\\");
		DZS_Files.MakeDirs(full.Substring(0, full.LastIndexOf("\\")));
		DZS_Files.Write(full, text);
		m_Paths.Set(b.m_Id, rel);
		m_GroupFiles++;
		return rel;
	}

	// The objects of block 'at' as they stand in the parsed file, null when the block there is another one or has none.
	protected DZS_SrcNode ObjectsOf(int at, string id)
	{
		DZS_SrcNode blocks = m_Result.m_Doc.m_Root.Get("blocks");
		if (!blocks || !blocks.IsArr() || at >= blocks.Count())
			return null;
		DZS_SrcNode block = blocks.m_Items[at];
		DZS_SrcNode named = block.Get("id");
		if (!named || named.m_Str != id)
			return null;
		DZS_SrcNode data = block.Get("data");
		if (!data)
			return null;
		DZS_SrcNode objs = data.Get("objects");
		if (!objs || !objs.IsArr())
			return null;
		return objs;
	}

	// Whether every object has only the game's own members, each once; anything else (extensions, members of other tools)
	// goes the long way through the group file, which sorts it out. False while not all are checked.
	protected bool StepPlain(float ms)
	{
		int t0 = TickCount(0);
		while (m_ObjAt < m_Objs.Count())
		{
			if (!Plain(m_Objs.m_Items[m_ObjAt]))
			{
				m_Objs = null;
				return true;
			}
			m_ObjAt++;
			if ((m_ObjAt & 63) == 0 && DZS_Job.Over(t0, ms))
				return false;
		}
		return true;
	}

	protected static bool Plain(DZS_SrcNode o)
	{
		if (!o.IsObj())
			return false;
		int seen = 0;
		foreach (string k : o.m_Keys)
		{
			int bit = 0;
			if (k == "name")
				bit = 1;
			else if (k == "pos")
				bit = 2;
			else if (k == "ypr")
				bit = 4;
			else if (k == "scale")
				bit = 8;
			else if (k == "enableCEPersistency")
				bit = 16;
			else if (k == "customString")
				bit = 32;
			if (bit == 0)
				return false;
			if ((seen & bit) != 0)
				return false;
			seen = seen | bit;
		}
		return true;
	}

	protected void TakeDirect(DZS_PatchBlock b)
	{
		DZS_SrcNode objs = m_Objs;
		array<string> mark = {"The objects of this group were read from the project file.\n"};
		string rel = WriteGroup(b, mark);
		m_Result.m_Direct.Set(rel, objs);
	}

	// The base's loot files into the working folder and the patcher run on them for the project's loot.
	protected void PrepareLoot()
	{
		m_Phase = DONE;
		m_Share = 0.5;
		m_BaseDir = DZS_WorkFolder.UsableBase(m_Result.m_Base, m_MapKey, m_Issues);
		// without the base's loot files the loot editor shows nothing: the project's loot is kept as it is
		if (m_BaseDir == "")
		{
			m_LootKeep.m_All = true;
			if (DZS_WorkFolder.NeedsBase(m_Root))
				m_Issues.Add(DZS_Issue.WARNING, "Basis des Projekts fehlt — Loot lässt sich erst nach dem Laden der Vanilla-Mission bearbeiten", "The project's base is missing — loot can be edited only after the vanilla mission is fetched");
			return;
		}
		if (!DZS_WorkFolder.CopyLoot(m_BaseDir, m_MapKey, m_Dir))
		{
			m_LootKeep.m_All = true;
			if (DZS_WorkFolder.NeedsBase(m_Root))
				m_Issues.Add(DZS_Issue.WARNING, "Die Basis hat keine Loot-Dateien (mapgroupproto.xml, mapgrouppos.xml)", "The base has no loot files (mapgroupproto.xml, mapgrouppos.xml)");
			return;
		}
		DZS_PatchProject lp = DZS_WorkFolder.LootPart(m_Project, m_Types, m_Result.m_Origin, m_LootBlockAt, m_LootChangeAt);
		if (lp.m_Blocks.Count() + lp.m_Changes.Count() == 0)
			return;
		m_Originals = DZS_ApplyStore.Originals(m_BaseDir);
		m_Run = DZS_Patcher.Begin(lp, m_BaseDir, m_Originals);
		m_Phase = PATCH;
	}

	protected void WriteLoot()
	{
		SetStep("Loot-Dateien", "loot files");
		DZS_WorkFolder.WriteLoot(m_Run, m_Dir, m_Issues, m_LootKeep, m_LootBlockAt, m_LootChangeAt);
	}

	// The project's own loot types with their text in the base: from the base's mapgroupproto.xml as the patcher read
	// it (read again only when the run did not read it).
	protected void Origins()
	{
		if (!m_Run || m_Types.Count() == 0)
			return;
		DZS_PatchFile pf = m_Run.m_Files.m_Files.Get(DZS_LootFiles.PROTO);
		if (pf && pf.Ok() && pf.m_Xml && pf.m_Xml.m_Root && pf.m_Xml.m_Root.m_Name == "prototype")
		{
			map<string, int> first = new map<string, int>();
			DZS_XmlNode root = pf.m_Xml.m_Root;
			for (int i = 0; i < root.m_Children.Count(); i++)
			{
				DZS_XmlNode g = root.m_Children[i];
				if (g.m_Name != "group")
					continue;
				string key = g.Get("name");
				if (key == "")
					continue;
				key.ToLower();
				if (!first.Contains(key))
					first.Set(key, i);
			}
			foreach (string t : m_Types)
			{
				string low = t;
				low.ToLower();
				string orig = "";
				int at;
				if (first.Find(low, at))
					orig = pf.m_Xml.Raw(root.m_Children[at]);
				m_Result.m_Origin.m_OwnTypes.Insert(t);
				m_Result.m_Origin.m_Origs.Insert(orig);
			}
			return;
		}
		DZS_WorkFolder.OriginsFromBase(m_BaseDir, m_Originals, m_Dir, m_Types, m_Result.m_Origin);
	}
}
