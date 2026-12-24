// A save that sends only what changed since the project file dzbot holds from this editor's last save: operations
// on that tree (dzbot's EditorProjectPatch splices them into its text). Objects are matched by their element ids, so
// inserted and removed ones are found; a list in another order, other blocks or too many changes send the whole file.
// Every text the patch carries is written as the whole file writes it at that place, so dzbot's file stays the same
// bytes the editor would have sent.
class DZS_DzbotPatch
{
	ref DZS_Json m_Ops = DZS_Json.Arr();
	int m_Changed;

	// The patch's text, null when only the whole file can carry the change.
	static array<string> Make(DZS_Json oldRoot, map<string, ref array<string>> oldIds, DZS_Json newRoot, map<string, ref array<string>> newIds, out int changed)
	{
		changed = 0;
		if (!oldRoot || !newRoot || !oldRoot.IsObj() || !newRoot.IsObj() || !SameKeys(oldRoot, newRoot))
			return null;
		DZS_DzbotPatch p = new DZS_DzbotPatch();
		foreach (string key : newRoot.m_Keys)
		{
			DZS_Json o = oldRoot.Get(key);
			DZS_Json n = newRoot.Get(key);
			DZS_Json path = DZS_Json.Arr();
			path.Add(DZS_Json.Str(key));
			if (key == "blocks")
			{
				if (!p.Blocks(o, n, oldIds, newIds))
					return null;
			}
			else if (!Equal(o, n))
				p.Value(path, n, 1);
		}
		changed = p.m_Changed;
		DZS_Json root = DZS_Json.Obj();
		root.Set("ops", p.m_Ops);
		return root.ToChunks();
	}

	protected bool Blocks(DZS_Json o, DZS_Json n, map<string, ref array<string>> oldIds, map<string, ref array<string>> newIds)
	{
		if (!o || !n || !o.IsArr() || !n.IsArr() || o.Count() != n.Count())
			return false;
		for (int i = 0; i < n.Count(); i++)
		{
			DZS_Json ob = o.At(i);
			DZS_Json nb = n.At(i);
			string id = nb.GetStr("id");
			if (!ob.IsObj() || !nb.IsObj() || ob.GetStr("id") != id)
				return false;
			DZS_Json path = DZS_Json.Arr();
			path.Add(DZS_Json.Str("blocks"));
			path.Add(DZS_Json.Int(i));
			DZS_Json od = ob.Get("data");
			DZS_Json nd = nb.Get("data");
			bool lists = false;
			if (od && nd && od.IsObj() && nd.IsObj() && od.Get("objects") && nd.Get("objects"))
				lists = od.Get("objects").IsArr() && nd.Get("objects").IsArr();
			if (!lists || !SameExcept(ob, nb, "data") || !SameExcept(od, nd, "objects"))
			{
				if (!Equal(ob, nb))
					Value(path, nb, 2);
				continue;
			}
			path.Add(DZS_Json.Str("data"));
			path.Add(DZS_Json.Str("objects"));
			if (!Objects(od.Get("objects"), nd.Get("objects"), oldIds.Get(id), newIds.Get(id), path))
				return false;
		}
		return true;
	}

	// pending splice: base index, removed texts' checksums, inserted texts
	protected int m_At = -1;
	protected ref array<string> m_Removed;
	protected ref array<string> m_Insert;

	protected bool Objects(DZS_Json o, DZS_Json n, array<string> a, array<string> b, DZS_Json path)
	{
		int lo = o.Count();
		int ln = n.Count();
		if (lo == 0 || ln == 0)
		{
			if (lo != ln)
				Value(path, n, 4);
			return true;
		}
		if (!a || !b || a.Count() != lo || b.Count() != ln)
			return false;
		map<string, int> inOld = new map<string, int>();
		map<string, int> inNew = new map<string, int>();
		for (int k = 0; k < lo; k++)
			inOld.Set(a[k], k);
		for (int m = 0; m < ln; m++)
			inNew.Set(b[m], m);
		if (inOld.Count() != lo || inNew.Count() != ln)
			return false;
		// more changed objects than half the list: the whole file is cheaper
		int limit = lo / 2 + 50;
		int before = m_Changed;
		int i = 0;
		int j = 0;
		while (i < lo || j < ln)
		{
			if (i < lo && j < ln && a[i] == b[j])
			{
				if (Equal(o.At(i), n.At(j)))
					Flush(path, lo);
				else
				{
					Take(path, lo, i);
					m_Removed.Insert(DZS_Sha256.OfText(Compact(o.At(i))));
					m_Insert.Insert(Compact(n.At(j)));
				}
				i++;
				j++;
			}
			else if (j < ln && !inOld.Contains(b[j]))
			{
				Take(path, lo, i);
				m_Insert.Insert(Compact(n.At(j)));
				j++;
			}
			else if (i < lo && !inNew.Contains(a[i]))
			{
				Take(path, lo, i);
				m_Removed.Insert(DZS_Sha256.OfText(Compact(o.At(i))));
				i++;
			}
			else
				return false;
			if (m_Changed - before > limit)
				return false;
		}
		Flush(path, lo);
		return true;
	}

	// Continues the pending splice when it reaches base index at, else starts one there.
	protected void Take(DZS_Json path, int length, int at)
	{
		if (m_At >= 0 && m_At + m_Removed.Count() == at)
			return;
		Flush(path, length);
		m_At = at;
		m_Removed = new array<string>();
		m_Insert = new array<string>();
	}

	protected void Flush(DZS_Json path, int length)
	{
		if (m_At < 0)
			return;
		DZS_Json op = DZS_Json.Obj();
		op.Set("path", path);
		op.Set("length", DZS_Json.Int(length));
		op.Set("at", DZS_Json.Int(m_At));
		op.Set("remove", DZS_Json.Int(m_Removed.Count()));
		DZS_Json removed = DZS_Json.Arr();
		foreach (string sum : m_Removed)
			removed.Add(DZS_Json.Str(sum));
		op.Set("removed", removed);
		DZS_Json insert = DZS_Json.Arr();
		foreach (string raw : m_Insert)
			insert.Add(DZS_Json.Str(raw));
		op.Set("insert", insert);
		m_Ops.Add(op);
		m_Changed += Math.Max(m_Removed.Count(), m_Insert.Count());
		m_At = -1;
		m_Removed = null;
		m_Insert = null;
	}

	protected void Value(DZS_Json path, DZS_Json value, int depth)
	{
		DZS_Json op = DZS_Json.Obj();
		op.Set("path", path);
		op.Set("value", DZS_Json.Str(DZS_JsonWriteSteps.Text(value, 5, depth)));
		m_Ops.Add(op);
		m_Changed++;
	}

	// An object of a list at depth 5 as the file holds it: on one line.
	static string Compact(DZS_Json v)
	{
		array<string> pieces = v.ToChunks();
		string text = "";
		foreach (string piece : pieces)
			text += piece;
		return text;
	}

	static bool SameKeys(DZS_Json a, DZS_Json b)
	{
		if (a.m_Keys.Count() != b.m_Keys.Count())
			return false;
		for (int i = 0; i < a.m_Keys.Count(); i++)
		{
			if (a.m_Keys[i] != b.m_Keys[i])
				return false;
		}
		return true;
	}

	// Two objects equal in every member but one (which both must have).
	static bool SameExcept(DZS_Json a, DZS_Json b, string skip)
	{
		if (!SameKeys(a, b))
			return false;
		foreach (string key : a.m_Keys)
		{
			if (key != skip && !Equal(a.Get(key), b.Get(key)))
				return false;
		}
		return true;
	}

	// The same value written the same way: types, number texts, members in order.
	static bool Equal(DZS_Json a, DZS_Json b)
	{
		if (a == b)
			return true;
		if (!a || !b)
			return false;
		if (a.m_Type != b.m_Type)
			return false;
		if (a.m_Type == DZS_Json.ARR)
		{
			if (a.Count() != b.Count())
				return false;
			for (int i = 0; i < a.Count(); i++)
			{
				if (!Equal(a.At(i), b.At(i)))
					return false;
			}
			return true;
		}
		if (a.m_Type == DZS_Json.OBJ)
		{
			if (!SameKeys(a, b))
				return false;
			foreach (string key : a.m_Keys)
			{
				if (!Equal(a.Get(key), b.Get(key)))
					return false;
			}
			return true;
		}
		if (a.m_Type == DZS_Json.BOOL)
			return a.m_Bool == b.m_Bool;
		return a.m_Str == b.m_Str;
	}
}
