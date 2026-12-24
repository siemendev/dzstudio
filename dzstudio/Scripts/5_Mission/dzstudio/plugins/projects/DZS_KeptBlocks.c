// Blocks and changes of a project file that no part of the editor takes over when it opens — kinds it has no editor
// for (events without positions, items, globals, presets, restricted areas …, written by another tool, an AI or
// another program), layer entries a layer would not write back as they are (DZS_LayerTake), loot entries the loot
// editor does not take over (DZS_LootKeep: not fitting the base, or no loot files of the base). They are carried over
// unchanged, extensions included, and written back at every save, so a save never drops what the editor cannot show.
//
// Opening puts them into the project's plugin entries under NAME (the working folder's project part, then the
// projects:plugins companion); every build of the project file appends them after the editor's own blocks and changes.
// They are taken anew from the file at every open, and never written into the editor extension's data.
class DZS_KeptBlocks
{
	static const string NAME = "kept";

	// {blocks, changes, slug?} of the root that the open leaves to nobody, null when there are none. part: the editor
	// part the open goes on with (its "plugins"); lootKeep: loot entries the loot editor does not take over.
	static DZS_Json Of(DZS_Json root, DZS_Json part, DZS_LootKeep lootKeep = null)
	{
		map<string, bool> layerBlocks = new map<string, bool>();
		map<string, bool> layerChanges = new map<string, bool>();
		DZS_Json plugins = part.Get("plugins");
		if (plugins && plugins.IsObj())
		{
			for (int p = 0; p < plugins.m_Keys.Count(); p++)
			{
				if (plugins.m_Keys[p] == NAME)
					continue;
				DZS_Json frag = plugins.Get(plugins.m_Keys[p]);
				if (!frag || !frag.IsObj())
					continue;
				DZS_Json fb = frag.Get("blocks");
				if (fb && fb.IsArr())
				{
					for (int i = 0; i < fb.Count(); i++)
					{
						DZS_Json one = fb.At(i);
						if (one.IsObj())
							layerBlocks.Set(one.GetStr("id"), true);
					}
				}
				DZS_Json fc = frag.Get("changes");
				if (fc && fc.IsArr())
				{
					for (int k = 0; k < fc.Count(); k++)
					{
						DZS_Json two = fc.At(k);
						if (two.IsObj())
							layerChanges.Set(DZS_ProjectRefs.ChangeRef(two), true);
					}
				}
			}
		}
		DZS_Json blocks = DZS_Json.Arr();
		DZS_Json changes = DZS_Json.Arr();
		DZS_Json rb = root.Get("blocks");
		if (rb && rb.IsArr())
		{
			for (int b = 0; b < rb.Count(); b++)
			{
				DZS_Json block = rb.At(b);
				if (!block.IsObj())
					continue;
				string kind = block.GetStr("kind");
				bool lootTaken = kind.IndexOf("loot") == 0 && !(lootKeep && lootKeep.Keeps(true, b));
				if (kind == "spawnerGroup" || lootTaken || layerBlocks.Contains(block.GetStr("id")))
					continue;
				blocks.Add(block);
			}
		}
		DZS_Json rc = root.Get("changes");
		if (rc && rc.IsArr())
		{
			for (int c = 0; c < rc.Count(); c++)
			{
				DZS_Json change = rc.At(c);
				if (!change.IsObj())
					continue;
				bool lootChanged = change.GetStr("block").IndexOf("loot") == 0 && !(lootKeep && lootKeep.Keeps(false, c));
				if (lootChanged || layerChanges.Contains(DZS_ProjectRefs.ChangeRef(change)))
					continue;
				changes.Add(change);
			}
		}
		string slug = root.GetStr("slug");
		if (blocks.Count() == 0 && changes.Count() == 0 && slug == "")
			return null;
		DZS_Json kept = DZS_Json.Obj();
		kept.Set("blocks", blocks);
		kept.Set("changes", changes);
		if (slug != "")
		{
			DZS_Json sj = DZS_Json.Str(slug);
			kept.Set("slug", sj);
		}
		return kept;
	}

	// The part the open goes on with, with the kept entries of the root under plugins.kept (an older one replaced).
	static void Put(DZS_Json root, DZS_Json part, DZS_LootKeep lootKeep = null)
	{
		DZS_Json plugins = part.Get("plugins");
		if (plugins && plugins.IsObj())
			plugins.Remove(NAME);
		DZS_Json kept = Of(root, part, lootKeep);
		if (!kept)
			return;
		if (!plugins || !plugins.IsObj())
		{
			plugins = DZS_Json.Obj();
			part.Set("plugins", plugins);
		}
		plugins.Set(NAME, kept);
		int nb = kept.Get("blocks").Count();
		int nc = kept.Get("changes").Count();
		if (nb + nc > 0)
			DZS_Log.Info("project open: " + nb + " block(s) and " + nc + " change(s) carried over unchanged");
	}

	// The kept entries of the open project, null when there are none.
	static DZS_Json From(DZS_Instance inst)
	{
		if (!inst)
			return null;
		int v;
		string entries;
		if (!inst.GetCompanion(DZS_PROJECT_ID, DZS_LocalStore.GROUP_PLUGINS, v, entries))
			return null;
		string text = DZS_ProjectSections.Stored(entries, NAME);
		if (text == "")
			return null;
		// the same text every save of a session: read once (callers only read the tree and take its entries over)
		if (text == s_Text && s_Tree)
			return s_Tree;
		string err;
		DZS_Json kept = DZS_Json.ParseText(text, err);
		if (!kept || !kept.IsObj())
			return null;
		s_Text = text;
		s_Tree = kept;
		return kept;
	}

	protected static string s_Text;
	protected static ref DZS_Json s_Tree;

	// The kept blocks ('list' "blocks") or changes ("changes") of a kind, of entries From read; the layers show them
	// read-only.
	static array<ref DZS_Json> Entries(DZS_Json kept, string list, string kind)
	{
		array<ref DZS_Json> r = new array<ref DZS_Json>();
		if (!kept)
			return r;
		DZS_Json part = kept.Get(list);
		if (!part || !part.IsArr())
			return r;
		string member = "kind";
		if (list == "changes")
			member = "block";
		for (int i = 0; i < part.Count(); i++)
		{
			DZS_Json e = part.At(i);
			if (e.IsObj() && e.GetStr(member) == kind)
				r.Insert(e);
		}
		return r;
	}

	// A number of a kept entry ("" when it is none).
	static string Num(DZS_Json o, string key)
	{
		if (!o || !o.IsObj())
			return "";
		DZS_Json v = o.Get(key);
		if (!v || !v.IsNum())
			return "";
		return v.m_Str;
	}

	// The panels' two lines for a kept entry.
	static string ReadOnlyTitle()
	{
		return DZS_Texts.Pick("Außerhalb von dzStudio angelegt", "Made outside dzStudio");
	}

	static string ReadOnlyHint()
	{
		string where = "";
		DZS_ProjectsPlugin pp = DZS_ProjectsPlugin.Cast(DZS_Kernel.Get().GetPlugin("projects"));
		if (pp && pp.m_Open)
		{
			DZS_StoreProvider sp = pp.ProviderOf(pp.m_Open.m_Folder);
			if (sp)
				where = sp.EditPlace();
		}
		if (where == "")
			return DZS_Texts.Pick("Nur sichtbar · dort bearbeiten, wo es angelegt wurde", "Shown only · edit it where it was made");
		return DZS_Texts.Pick("Nur sichtbar · dort bearbeiten (" + where + ")", "Shown only · edit it there (" + where + ")");
	}

	// Whether a rule of a kept block or change names the setting (as a whole word: a condition's field, a formula, a
	// setting or list it reads). Renaming such a setting here would leave that rule on the old name.
	static bool Uses(DZS_Instance inst, string name)
	{
		DZS_Json kept = From(inst);
		if (!kept || name == "")
			return false;
		array<string> lists = {"blocks", "changes"};
		foreach (string ln : lists)
		{
			DZS_Json part = kept.Get(ln);
			if (!part)
				continue;
			string text = DZS_Files.Join(part.ToChunks());
			int from = 0;
			while (from <= text.Length() - name.Length())
			{
				int at = text.IndexOfFrom(from, name);
				if (at < 0)
					break;
				int end = at + name.Length();
				if ((at == 0 || !Word(text.Get(at - 1))) && (end >= text.Length() || !Word(text.Get(end))))
					return true;
				from = at + 1;
			}
		}
		return false;
	}

	protected static bool Word(string c)
	{
		int a = c.ToAscii();
		return (a >= 97 && a <= 122) || (a >= 65 && a <= 90) || (a >= 48 && a <= 57) || a == 95;
	}

	// The kept entries after the editor's own in the project file; one the editor writes itself now (the same block id
	// or change ref — loot turned on after opening, a loot type made after all) is not written twice. keepSlug: the
	// file's slug stays (a project saved to a provider or a hosted session: the files of its own blocks keep
	// their names on the server); a local project's slug follows its name.
	static void AddTo(DZS_Json kept, DZS_Json root, bool keepSlug)
	{
		if (!kept)
			return;
		DZS_Json blocks = root.Get("blocks");
		DZS_Json changes = root.Get("changes");
		map<string, bool> ids = new map<string, bool>();
		map<string, bool> refs = new map<string, bool>();
		for (int i = 0; i < blocks.Count(); i++)
			ids.Set(blocks.At(i).GetStr("id"), true);
		for (int k = 0; k < changes.Count(); k++)
			refs.Set(DZS_ProjectRefs.ChangeRef(changes.At(k)), true);
		DZS_Json kb = kept.Get("blocks");
		if (kb && kb.IsArr())
		{
			for (int b = 0; b < kb.Count(); b++)
			{
				DZS_Json one = kb.At(b);
				if (one.IsObj() && !ids.Contains(one.GetStr("id")))
					blocks.Add(one);
			}
		}
		DZS_Json kc = kept.Get("changes");
		if (kc && kc.IsArr())
		{
			for (int c = 0; c < kc.Count(); c++)
			{
				DZS_Json two = kc.At(c);
				if (two.IsObj() && !refs.Contains(DZS_ProjectRefs.ChangeRef(two)))
					changes.Add(two);
			}
		}
		string slug = kept.GetStr("slug");
		if (slug != "" && keepSlug)
		{
			DZS_Json sj = DZS_Json.Str(slug);
			root.Set("slug", sj);
		}
	}
}
