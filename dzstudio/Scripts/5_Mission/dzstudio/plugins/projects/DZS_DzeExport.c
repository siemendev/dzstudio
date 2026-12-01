// .dze export: the project's objects as a DayZ Editor file (binary format version 8), written through FileSerializer
// as the DayZ Editor writes it. A model path keeps the Object Spawner's file values (offset taken off, angles in
// radians), as the DayZ Editor stores it too.
class DZS_DzeExport : Managed
{
	static const int VERSION = 8;
	static const int FLAGS = 30;
	static const int FLAG_PERSIST = 32;
	static const int FLAG_LOCKED = 64;
	static const int FLAG_HIDDEN = 1024;

	int m_Objects;
	int m_Custom;
	int m_Unprobed;
	protected ref map<string, string> m_Models = new map<string, string>();

	static string FileName(string name)
	{
		return DZS_PatchApply.FolderName(name) + ".dze";
	}

	// Seconds since 1970 (UTC), the DayZ Editor's DateTime.
	static int Now()
	{
		int y, mo, d, h, mi, s;
		GetYearMonthDayUTC(y, mo, d);
		GetHourMinuteSecondUTC(h, mi, s);
		int days = d - 1;
		for (int yy = 1970; yy < y; yy++)
		{
			days += 365;
			if (Leap(yy))
				days++;
		}
		array<int> lengths = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
		for (int m = 1; m < mo; m++)
		{
			days += lengths[m - 1];
			if (m == 2 && Leap(y))
				days++;
		}
		return days * 86400 + h * 3600 + mi * 60 + s;
	}

	static bool Leap(int y)
	{
		return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
	}

	static string Uid()
	{
		BiosUserManager um = GetGame().GetUserManager();
		if (!um || !um.GetTitleInitiator())
			return "";
		return um.GetTitleInitiator().GetUid();
	}

	// The model's name as the DayZ Editor stores it: the file name of the model without ".p3d".
	string ModelOf(string name)
	{
		string m;
		if (m_Models.Find(name, m))
			return m;
		string path = name;
		if (!DZS_Obj.IsModelPath(name))
		{
			path = "";
			GetGame().ConfigGetText("CfgVehicles " + name + " model", path);
		}
		path.Replace("/", "\\");
		int slash = path.LastIndexOf("\\");
		m = path.Substring(slash + 1, path.Length() - slash - 1);
		string low = m;
		low.ToLower();
		if (low.Length() > 4 && low.Substring(low.Length() - 4, 4) == ".p3d")
			m = m.Substring(0, m.Length() - 4);
		m_Models.Set(name, m);
		return m;
	}

	// Every object of every group, in the order of the object list.
	static array<string> ObjectIds(DZS_Instance inst)
	{
		array<string> ids = new array<string>();
		array<string> groups = inst.GetGroupIds();
		foreach (string g : groups)
		{
			array<string> children = inst.GetChildren(g);
			foreach (string id : children)
			{
				if (inst.GetKind(id) == DZS_KIND_OBJECT)
					ids.Insert(id);
			}
		}
		return ids;
	}

	// Written to a temporary file first, so a failed export leaves an older file of the same name whole.
	bool Write(DZS_Instance inst, string path)
	{
		string tmp = path + ".tmp";
		FileSerializer fs = new FileSerializer();
		if (!fs.Open(tmp, FileMode.WRITE))
			return false;
		string tag = "EditorBinned";
		int version = VERSION;
		string world = GetGame().GetWorldName();
		vector cam = GetGame().GetCurrentCameraPosition();
		string uid = Uid();
		int credits = 1;
		int now = Now();
		fs.Write(tag);
		fs.Write(version);
		fs.Write(world);
		fs.Write(cam);
		fs.Write(uid);
		fs.Write(credits);
		fs.Write(uid);
		fs.Write(now);
		fs.Write(now);
		array<string> ids = ObjectIds(inst);
		int count = ids.Count();
		fs.Write(count);
		foreach (string id : ids)
		{
			bool hidden = inst.IsHidden(id) || inst.IsHidden(inst.GetParent(id));
			WriteObject(fs, inst, id, hidden);
		}
		int none = 0;
		fs.Write(none);
		fs.Write(none);
		fs.Close();
		DeleteFile(path);
		bool ok = CopyFile(tmp, path);
		DeleteFile(tmp);
		return ok;
	}

	protected void WriteObject(FileSerializer fs, DZS_Instance inst, string id, bool hidden)
	{
		string name, pos, ypr, scale, persist, custom;
		inst.GetField(id, DZS_Obj.NAME, name);
		inst.GetField(id, DZS_Obj.POS, pos);
		inst.GetField(id, DZS_Obj.YPR, ypr);
		inst.GetField(id, DZS_Obj.SCALE, scale);
		inst.GetField(id, DZS_Obj.PERSIST, persist);
		inst.GetField(id, DZS_Obj.CUSTOM, custom);
		if (pos == "")
			pos = "0 0 0";
		if (ypr == "")
			ypr = "0 0 0";
		if (scale == "")
			scale = "1";
		DZS_Json read = DZS_SpawnerFormat.ReadOf(inst, id);
		bool unchanged = read && DZS_SpawnerFormat.SameSnapshot(read.Get("f"), DZS_SpawnerFormat.SnapshotOf(inst, id));
		string filePos, fileYpr;
		if (!DZS_SpawnerFormat.FileValues(name, pos, ypr, scale, read, unchanged, filePos, fileYpr))
			m_Unprobed++;
		if (custom != "")
			m_Custom++;
		float px, py, pz, ya, pa, ra, sc;
		DZS_Obj.ParseVec(filePos, px, py, pz);
		DZS_Obj.ParseVec(fileYpr, ya, pa, ra);
		DZS_F32.FromText(scale, sc);
		bool locked = inst.IsLocked(id);
		int flags = FLAGS;
		if (persist == "1")
			flags = flags | FLAG_PERSIST;
		if (locked)
			flags = flags | FLAG_LOCKED;
		if (hidden)
			flags = flags | FLAG_HIDDEN;
		vector p = Vector(px, py, pz);
		vector o = Vector(ya, pa, ra);
		string model = ModelOf(name);
		int none = 0;
		bool off = false;
		fs.Write(name);
		fs.Write(name);
		fs.Write(p);
		fs.Write(o);
		fs.Write(sc);
		fs.Write(flags);
		fs.Write(none);
		fs.Write(off);
		fs.Write(locked);
		fs.Write(off);
		fs.Write(off);
		fs.Write(model);
		fs.Write(none);
		m_Objects++;
	}
}

// Save dialog of the .dze export: browse the folders under $saves:, pick a file to replace or type a new name.
class DZS_DzeExportDialog : DZS_Dialog
{
	static string s_LastRel = "Editor";

	protected DZS_ProjectsPlugin m_P;
	protected string m_Rel;
	protected string m_Initial;
	protected int m_Objects;
	protected TextWidget m_Label;
	protected ref DZS_TextField m_Field;
	protected TextWidget m_Where;
	protected TextWidget m_RootText;
	protected int m_Entries;
	protected TextWidget m_Exists;
	protected TextWidget m_Empty;
	protected ref array<ref DZS_ListRow> m_Rows = new array<ref DZS_ListRow>();
	protected ref array<string> m_Kinds = new array<string>();
	protected bool m_ExistsNow;
	protected string m_Go;

	void DZS_DzeExportDialog(DZS_ProjectsPlugin p, string rel, string name, int objects)
	{
		m_P = p;
		m_Rel = rel;
		m_Initial = name;
		m_Objects = objects;
		if (!FolderExists(m_Rel))
			m_Rel = "";
		Setup(MEDIUM, DZS_Texts.Pick("Projekt", "Project"), DZS_Texts.Pick("Als .dze exportieren", "Export as .dze"), true);
		AddFootButtonLeft("folder", DZS_Texts.Pick("Neuer Ordner", "New folder"), "ghost");
		AddFootButton("cancel", DZS_Texts.Get("core.dialog.cancel"), "side");
		AddFootButton("export", DZS_Texts.Pick("Exportieren", "Export"), "main");
	}

	static string Dir(string rel)
	{
		if (rel == "")
			return "$saves:";
		return "$saves:" + rel;
	}

	static string FilePath(string rel, string name)
	{
		string leaf = DZS_DzeExport.FileName(name);
		if (rel == "")
			return "$saves:" + leaf;
		return "$saves:" + rel + "\\" + leaf;
	}

	static string Shown(string rel)
	{
		string r = DZS_DzeFileDialog.SavesShown();
		if (rel != "")
			r += "\\" + rel;
		return r;
	}

	// "DayZ › Editor › Basen": where the file goes, relative to the game's documents folder.
	static string Crumb(string rel)
	{
		string r = "DayZ";
		if (rel == "")
			return r;
		string tail = rel;
		tail.Replace("\\", " › ");
		return r + " › " + tail;
	}

	static string Parent(string rel)
	{
		int at = rel.LastIndexOf("\\");
		if (at < 0)
			return "";
		return rel.Substring(0, at);
	}

	static bool FolderExists(string rel)
	{
		if (rel == "")
			return true;
		int at = rel.LastIndexOf("\\");
		string leaf = rel.Substring(at + 1, rel.Length() - at - 1);
		leaf.ToLower();
		array<string> names;
		array<bool> folders;
		DZS_Files.List(Dir(Parent(rel)), names, folders);
		for (int i = 0; i < names.Count(); i++)
		{
			string n = names[i];
			n.ToLower();
			if (folders[i] && n == leaf)
				return true;
		}
		return false;
	}

	string Value()
	{
		string t = m_Field.GetText();
		t.TrimInPlace();
		if (t.Length() > 4)
		{
			string low = t;
			low.ToLower();
			if (low.Substring(low.Length() - 4, 4) == ".dze")
				t = t.Substring(0, t.Length() - 4);
		}
		return t;
	}

	override void BuildContent(Widget inner)
	{
		m_Label = DZS_W.Text(inner, DZS_Font.LABEL, 10, DZS_Color.Get("textQuiet"));
		m_Label.SetText(DZS_Texts.Upper(DZS_Texts.Pick("Dateiname", "File name")));
		m_Field = new DZS_TextField("projects.dzeName", "", "textMuted", 592);
		m_Field.Build(inner);
		m_Field.SetText(m_Initial);
		m_Field.m_OnCommit.Insert(OnFieldCommit);
		m_Exists = DZS_W.Text(inner, DZS_Font.READ, 13, DZS_Color.Get("warning"));
		m_Where = DZS_W.Text(inner, DZS_Font.READ, 14, DZS_Color.Get("text"));
		m_RootText = DZS_W.Text(inner, DZS_Font.READ, 12, DZS_Color.Get("textQuiet"));
		m_Empty = DZS_W.Text(inner, DZS_Font.READ, 14, DZS_Color.Get("textMuted"));
		m_Empty.SetText(DZS_Texts.Pick("Keine Unterordner und keine .dze-Dateien in diesem Ordner", "No subfolders and no .dze files in this folder"));
		Fill();
	}

	void OnFieldCommit(DZS_NumberField f, string typed, DZS_FieldResult r)
	{
		r.m_Ok = DZS_Names.ValidProjectName(Value());
	}

	// Rows of the current folder: one level up, the subfolders, then its .dze files.
	protected void Fill()
	{
		foreach (DZS_ListRow old : m_Rows)
			old.Destroy();
		m_Rows.Clear();
		m_Kinds.Clear();
		m_Scroll = 0;
		m_Where.SetText(DZS_W.Literal(Crumb(m_Rel)));
		m_RootText.SetText(DZS_W.Literal(Shown(m_Rel) + " · " + m_Objects + DZS_Texts.Pick(" Objekte", " objects")));
		if (m_Rel != "")
			AddRow("..", "up", "..", DZS_Texts.Pick("Eine Ebene höher", "One level up"), "");
		array<string> names;
		array<bool> folders;
		DZS_Files.List(Dir(m_Rel), names, folders);
		array<string> dirs = new array<string>();
		array<string> files = new array<string>();
		for (int i = 0; i < names.Count(); i++)
		{
			string low = names[i];
			low.ToLower();
			if (folders[i])
			{
				if (m_Rel != "" || low != "dzstudio")
					dirs.Insert(names[i]);
			}
			else if (low.Length() > 4 && low.Substring(low.Length() - 4, 4) == ".dze")
				files.Insert(names[i]);
		}
		dirs.Sort();
		files.Sort();
		foreach (string d : dirs)
			AddRow(d, "dir", d, DZS_Texts.Pick("Ordner öffnen", "Open folder"), DZS_Texts.Pick("Ordner", "Folder"));
		foreach (string f : files)
		{
			string path = Dir(m_Rel);
			if (m_Rel != "")
				path += "\\";
			path += f;
			string meta = DZS_DzeFileDialog.SizeText(DZS_DzeReader.FileSize(path)) + DZS_Texts.Pick(" · anklicken zum Ersetzen", " · click to replace");
			AddRow(f, "file", f, meta, ".dze");
		}
		m_Entries = dirs.Count() + files.Count();
		ClearFocusables();
		AddFocusField(m_Field);
		foreach (DZS_ListRow r : m_Rows)
			AddFocusHit(r.m_Hit);
		AddFootFocus();
		DZS_Log.Info("dze export dialog: " + Dir(m_Rel) + ", " + dirs.Count() + " folder(s), " + files.Count() + " file(s)");
	}

	protected void AddRow(string key, string kind, string name, string meta, string mark)
	{
		DZS_ListRow r = new DZS_ListRow(m_Inner, key, DZS_W.Literal(name), DZS_W.Literal(meta), mark);
		r.m_OnClick.Insert(OnRowClick);
		r.m_OnDouble.Insert(OnRowDouble);
		m_Rows.Insert(r);
		m_Kinds.Insert(kind);
	}

	protected string KindOf(DZS_ListRow r)
	{
		int i = m_Rows.Find(r);
		if (i < 0)
			return "";
		return m_Kinds[i];
	}

	void OnRowClick(DZS_ListRow r)
	{
		string kind = KindOf(r);
		if (kind == "file")
		{
			m_Field.SetText(r.m_Key.Substring(0, r.m_Key.Length() - 4));
			return;
		}
		m_Go = kind + ":" + r.m_Key;
	}

	void OnRowDouble(DZS_ListRow r)
	{
		if (KindOf(r) == "file")
		{
			OnRowClick(r);
			OnFoot("export");
			return;
		}
		OnRowClick(r);
	}

	// Rows are replaced outside their own click handler.
	protected void Navigate()
	{
		string go = m_Go;
		m_Go = "";
		if (go == "up:..")
			m_Rel = Parent(m_Rel);
		else if (go.IndexOf("dir:") == 0)
		{
			string d = go.Substring(4, go.Length() - 4);
			if (m_Rel == "")
				m_Rel = d;
			else
				m_Rel = m_Rel + "\\" + d;
		}
		else
			return;
		s_LastRel = m_Rel;
		Fill();
	}

	override float LayoutContent(float width)
	{
		DZS_W.Place(m_Label, 0, 0, width, DZS_Scale.Px(14));
		m_Field.Place(0, DZS_Scale.Px(18), DZS_Scale.Px(28));
		float y = DZS_Scale.Px(52);
		if (m_ExistsNow)
		{
			DZS_W.Place(m_Exists, 0, y, width, DZS_Scale.Px(20));
			y += DZS_Scale.Px(22);
		}
		DZS_W.Place(m_Where, 0, y + DZS_Scale.Px(4), width, DZS_Scale.Px(20));
		DZS_W.Place(m_RootText, 0, y + DZS_Scale.Px(24), width, DZS_Scale.Px(18));
		y += DZS_Scale.Px(50);
		foreach (DZS_ListRow r : m_Rows)
			y += r.Place(0, y, width, DZS_Scale.Px(44)) + DZS_Scale.Px(2);
		m_Empty.Show(m_Entries == 0);
		if (m_Entries == 0)
		{
			DZS_W.Place(m_Empty, 0, y, width, DZS_Scale.Px(24));
			y += DZS_Scale.Px(28);
		}
		return y;
	}

	override void UpdateContent(float dt)
	{
		if (m_Go != "")
			Navigate();
		m_Field.Refresh();
		string name = Value();
		bool ok = DZS_Names.ValidProjectName(name);
		string leaf = DZS_DzeExport.FileName(name);
		bool exists = ok && DZS_Files.Exists(FilePath(m_Rel, name));
		foreach (int i, DZS_ListRow r : m_Rows)
		{
			bool sel = m_Kinds[i] == "file" && r.m_Key == leaf;
			if (r.m_Selected != sel)
				r.SetSelected(sel);
		}
		m_ExistsNow = exists;
		m_Exists.Show(exists);
		if (exists)
			m_Exists.SetText(DZS_W.Literal(leaf + DZS_Texts.Pick(" gibt es hier schon und wird ersetzt.", " already exists here and will be replaced.")));
		DZS_Button main = FootButton("export");
		if (!main)
			return;
		string label = DZS_Texts.Pick("Exportieren", "Export");
		if (exists)
			label = DZS_Texts.Pick("Ersetzen", "Replace");
		if (main.GetLabel() != label)
			main.SetLabel(label);
		if (main.m_Hit.m_Enabled != ok)
			main.SetEnabled(ok, DZS_Texts.Pick("Name: 1–60 Zeichen, nicht nur Leerzeichen", "Name: 1–60 characters, not only spaces"));
	}

	override void OnFoot(string tag)
	{
		string name = Value();
		if (tag == "export")
		{
			if (!DZS_Names.ValidProjectName(name))
				return;
			s_LastRel = m_Rel;
			Close();
			m_P.ExportDze(m_Rel, name);
			return;
		}
		if (tag == "folder")
		{
			Close();
			DZS_DzeFolderDialog fd = new DZS_DzeFolderDialog(m_P, m_Rel, name);
			fd.Open();
			return;
		}
		Close();
	}
}

// "New folder" of the export dialog; it opens again inside the new folder.
class DZS_DzeFolderDialog : DZS_NameDialog
{
	protected DZS_ProjectsPlugin m_P;
	protected string m_Rel;
	protected string m_Name;

	void DZS_DzeFolderDialog(DZS_ProjectsPlugin p, string rel, string name)
	{
		m_P = p;
		m_Rel = rel;
		m_Name = name;
		string info = DZS_Texts.Pick("In ", "In ") + DZS_DzeExportDialog.Crumb(rel);
		SetupName(DZS_Texts.Pick("Als .dze exportieren", "Export as .dze"), DZS_Texts.Pick("Neuer Ordner", "New folder"), DZS_Texts.Pick("Neuer Ordner", "New folder"), DZS_W.Literal(info), "create", DZS_Texts.Pick("Anlegen", "Create"));
	}

	override void OnFoot(string tag)
	{
		string rel = m_Rel;
		if (tag == "create")
		{
			string name = Value();
			if (!DZS_Names.ValidProjectName(name))
				return;
			string folder = DZS_PatchApply.FolderName(name);
			if (rel != "")
				rel += "\\";
			rel += folder;
			DZS_Files.MakeDirs(DZS_DzeExportDialog.Dir(rel));
			DZS_Log.Info("dze export: folder " + DZS_DzeExportDialog.Dir(rel) + " made, exists " + DZS_DzeExportDialog.FolderExists(rel));
		}
		Close();
		m_P.OpenDzeExportDialog(rel, m_Name);
	}
}
