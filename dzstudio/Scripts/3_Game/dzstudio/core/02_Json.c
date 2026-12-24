// Own JSON tree: reads strings of any length (the game's reader cuts them at 1023 bytes), keeps
// numbers as their source text and object keys in their order.
class DZS_Json : Managed
{
	static const int NUL = 0;
	static const int BOOL = 1;
	static const int NUM = 2;
	static const int STR = 3;
	static const int ARR = 4;
	static const int OBJ = 5;

	int m_Type;
	string m_Str;
	bool m_Bool;
	ref array<ref DZS_Json> m_Items;
	ref array<string> m_Keys;
	ref map<string, ref DZS_Json> m_Map;
	// the value written on one line, kept by DZS_JsonWriteSteps for a value it writes again unchanged; Set and Add
	// drop it (a value whose children are changed in place must not be given one)
	string m_Line;

	static DZS_Json Obj()
	{
		DZS_Json j = new DZS_Json();
		j.m_Type = OBJ;
		j.m_Keys = new array<string>();
		j.m_Map = new map<string, ref DZS_Json>();
		return j;
	}

	static DZS_Json Arr()
	{
		DZS_Json j = new DZS_Json();
		j.m_Type = ARR;
		j.m_Items = new array<ref DZS_Json>();
		return j;
	}

	static DZS_Json Str(string s)
	{
		DZS_Json j = new DZS_Json();
		j.m_Type = STR;
		j.m_Str = s;
		return j;
	}

	static DZS_Json Num(string raw)
	{
		DZS_Json j = new DZS_Json();
		j.m_Type = NUM;
		j.m_Str = raw;
		return j;
	}

	static DZS_Json Int(int v)
	{
		return Num(v.ToString());
	}

	static DZS_Json Boolean(bool b)
	{
		DZS_Json j = new DZS_Json();
		j.m_Type = BOOL;
		j.m_Bool = b;
		return j;
	}

	static DZS_Json Null()
	{
		return new DZS_Json();
	}

	bool IsObj() { return m_Type == OBJ; }
	bool IsArr() { return m_Type == ARR; }
	bool IsStr() { return m_Type == STR; }
	bool IsNum() { return m_Type == NUM; }
	bool IsBool() { return m_Type == BOOL; }

	DZS_Json Set(string key, DZS_Json v)
	{
		m_Line = "";
		if (!m_Map.Contains(key))
			m_Keys.Insert(key);
		m_Map.Set(key, v);
		return this;
	}

	// Deep copy made by the game module: values a mission-module plugin built must not live on in
	// kernel data after the mission module is unloaded (seen as a crash when flushing the settings).
	DZS_Json Clone()
	{
		DZS_Json c = new DZS_Json();
		c.m_Type = m_Type;
		c.m_Str = m_Str;
		c.m_Bool = m_Bool;
		if (m_Type == ARR)
		{
			c.m_Items = new array<ref DZS_Json>();
			for (int i = 0; i < m_Items.Count(); i++)
			{
				DZS_Json item = m_Items[i];
				DZS_Json itemCopy = item.Clone();
				c.m_Items.Insert(itemCopy);
			}
		}
		else if (m_Type == OBJ)
		{
			c.m_Keys = new array<string>();
			c.m_Map = new map<string, ref DZS_Json>();
			for (int n = 0; n < m_Keys.Count(); n++)
			{
				string key = m_Keys[n];
				DZS_Json value = m_Map.Get(key);
				DZS_Json valueCopy = value.Clone();
				c.m_Keys.Insert(key);
				c.m_Map.Set(key, valueCopy);
			}
		}
		return c;
	}

	void Remove(string key)
	{
		if (!m_Map.Contains(key))
			return;
		m_Map.Remove(key);
		m_Keys.RemoveOrdered(m_Keys.Find(key));
	}

	DZS_Json Get(string key)
	{
		if (m_Type != OBJ)
			return null;
		return m_Map.Get(key);
	}

	bool Has(string key)
	{
		return m_Type == OBJ && m_Map.Contains(key);
	}

	DZS_Json Add(DZS_Json v)
	{
		m_Line = "";
		m_Items.Insert(v);
		return this;
	}

	int Count()
	{
		if (m_Type == ARR)
			return m_Items.Count();
		if (m_Type == OBJ)
			return m_Keys.Count();
		return 0;
	}

	DZS_Json At(int i)
	{
		return m_Items[i];
	}

	string GetStr(string key, string def = "")
	{
		DZS_Json v = Get(key);
		if (!v || v.m_Type != STR)
			return def;
		return v.m_Str;
	}

	int GetInt(string key, int def = 0)
	{
		DZS_Json v = Get(key);
		if (!v || v.m_Type != NUM)
			return def;
		return v.m_Str.ToInt();
	}

	bool GetBool(string key, bool def = false)
	{
		DZS_Json v = Get(key);
		if (!v || v.m_Type != BOOL)
			return def;
		return v.m_Bool;
	}

	// ---- writing ----

	array<string> ToChunks(bool pretty = false)
	{
		DZS_TextWriter w = new DZS_TextWriter();
		Write(w, pretty, 0);
		if (pretty)
			w.Append("\n");
		return w.Finish();
	}

	void Write(DZS_TextWriter w, bool pretty, int depth)
	{
		if (!pretty && m_Line != "")
		{
			w.Append(m_Line);
			return;
		}
		if (m_Type == NUL)
			w.Append("null");
		else if (m_Type == BOOL)
			w.Append(DZS_Str.Bool(m_Bool));
		else if (m_Type == NUM)
			w.Append(m_Str);
		else if (m_Type == STR)
			WriteString(w, m_Str);
		else if (m_Type == ARR)
		{
			if (m_Items.Count() == 0)
			{
				w.Append("[]");
				return;
			}
			w.Append("[");
			for (int i = 0; i < m_Items.Count(); i++)
			{
				if (i > 0)
					w.Append(",");
				if (pretty)
					w.Append("\n" + Indent(depth + 1));
				DZS_Json wi = m_Items[i];
				wi.Write(w, pretty, depth + 1);
			}
			if (pretty)
				w.Append("\n" + Indent(depth));
			w.Append("]");
		}
		else
		{
			if (m_Keys.Count() == 0)
			{
				w.Append("{}");
				return;
			}
			w.Append("{");
			for (int k = 0; k < m_Keys.Count(); k++)
			{
				if (k > 0)
					w.Append(",");
				if (pretty)
					w.Append("\n" + Indent(depth + 1));
				WriteString(w, m_Keys[k]);
				if (pretty)
					w.Append(": ");
				else
					w.Append(":");
				string wk = m_Keys[k];
				DZS_Json wv = m_Map.Get(wk);
				wv.Write(w, pretty, depth + 1);
			}
			if (pretty)
				w.Append("\n" + Indent(depth));
			w.Append("}");
		}
	}

	static string Indent(int depth)
	{
		string s = "";
		for (int i = 0; i < depth; i++)
			s += "    ";
		return s;
	}

	static void WriteString(DZS_TextWriter w, string s)
	{
		string q = Escaped(s);
		w.Append("\"");
		w.Append(q);
		w.Append("\"");
	}

	// The control characters 1–31 and their escapes, made once.
	protected static ref array<string> s_Ctl;
	protected static ref array<string> s_CtlEsc;

	// The game's Replace cuts its result at 5119 bytes; a slice this long stays below that even if every byte
	// becomes \u00XX.
	static const int ESCAPE_SLICE = 800;

	// s escaped for a JSON string with the game's own IndexOf and Replace: a loop over every byte took half a second
	// for a step of a few hundred objects in a session.
	static string Escaped(string s)
	{
		int n = s.Length();
		if (n <= ESCAPE_SLICE)
			return EscapedSlice(s);
		string r = "";
		int start = 0;
		while (start < n)
		{
			int end = DZS_Utf8.SafeCut(s, Math.Min(start + ESCAPE_SLICE, n));
			if (end <= start)
				end = Math.Min(start + ESCAPE_SLICE, n);
			string part = s.Substring(start, end - start);
			string done = EscapedSlice(part);
			r += done;
			start = end;
		}
		return r;
	}

	// Backslashes first: the escapes after them bring their own.
	protected static string EscapedSlice(string s)
	{
		if (!s_Ctl)
		{
			s_Ctl = new array<string>();
			s_CtlEsc = new array<string>();
			for (int b = 1; b < 32; b++)
			{
				string esc = "\\u00" + HexByte(b);
				if (b == 8) esc = "\\b";
				else if (b == 9) esc = "\\t";
				else if (b == 10) esc = "\\n";
				else if (b == 12) esc = "\\f";
				else if (b == 13) esc = "\\r";
				s_Ctl.Insert(b.AsciiToString());
				s_CtlEsc.Insert(esc);
			}
		}
		string r = s;
		if (r.IndexOf("\\") >= 0)
			r.Replace("\\", "\\\\");
		if (r.IndexOf("\"") >= 0)
			r.Replace("\"", "\\\"");
		for (int i = 0; i < s_Ctl.Count(); i++)
		{
			if (r.IndexOf(s_Ctl[i]) >= 0)
				r.Replace(s_Ctl[i], s_CtlEsc[i]);
		}
		return r;
	}

	static string HexByte(int b)
	{
		string digits = "0123456789abcdef";
		string hi = digits.Get(b >> 4);
		string lo = digits.Get(b & 15);
		return hi + lo;
	}

	// ---- reading ----

	static DZS_Json Parse(array<string> chunks, out string error)
	{
		DZS_TextReader r = new DZS_TextReader(chunks);
		error = "";
		DZS_Json v = ParseValue(r, error, 0);
		if (error != "")
			return null;
		r.SkipWhitespace();
		if (!r.AtEnd())
		{
			error = "trailing characters";
			return null;
		}
		return v;
	}

	static DZS_Json ParseText(string text, out string error)
	{
		// the reader copies its current chunk for every character it looks at: one long chunk made parsing quadratic
		DZS_TextWriter w = new DZS_TextWriter(1000);
		w.Append(text);
		return Parse(w.Finish(), error);
	}

	protected static DZS_Json ParseValue(DZS_TextReader r, out string error, int depth)
	{
		if (depth > 64)
		{
			error = "nesting too deep";
			return null;
		}
		r.SkipWhitespace();
		if (r.AtEnd())
		{
			error = "unexpected end";
			return null;
		}
		string c = r.Peek();
		if (c == "{")
		{
			r.Next();
			DZS_Json o = Obj();
			r.SkipWhitespace();
			if (r.Peek() == "}")
			{
				r.Next();
				return o;
			}
			while (true)
			{
				r.SkipWhitespace();
				if (r.Peek() != "\"")
				{
					error = "expected key";
					return null;
				}
				r.Next();
				string key = ParseStringBody(r, error);
				if (error != "")
					return null;
				r.SkipWhitespace();
				if (r.Next() != ":")
				{
					error = "expected ':'";
					return null;
				}
				DZS_Json val = ParseValue(r, error, depth + 1);
				if (error != "")
					return null;
				o.Set(key, val);
				r.SkipWhitespace();
				string sep = r.Next();
				if (sep == "}")
					return o;
				if (sep != ",")
				{
					error = "expected ',' or '}'";
					return null;
				}
			}
		}
		if (c == "[")
		{
			r.Next();
			DZS_Json a = Arr();
			r.SkipWhitespace();
			if (r.Peek() == "]")
			{
				r.Next();
				return a;
			}
			while (true)
			{
				DZS_Json item = ParseValue(r, error, depth + 1);
				if (error != "")
					return null;
				a.Add(item);
				r.SkipWhitespace();
				string sep2 = r.Next();
				if (sep2 == "]")
					return a;
				if (sep2 != ",")
				{
					error = "expected ',' or ']'";
					return null;
				}
			}
		}
		if (c == "\"")
		{
			r.Next();
			string s = ParseStringBody(r, error);
			if (error != "")
				return null;
			return Str(s);
		}
		if (c == "t" || c == "f" || c == "n")
		{
			string word = r.ReadRun(" \t\r\n,]}");
			if (word == "true")
				return Boolean(true);
			if (word == "false")
				return Boolean(false);
			if (word == "null")
				return Null();
			error = "bad literal";
			return null;
		}
		string num = r.ReadRun(" \t\r\n,]}");
		if (num == "" || !IsNumberText(num))
		{
			error = "bad value";
			return null;
		}
		return Num(num);
	}

	static bool IsNumberText(string s)
	{
		string allowed = "0123456789+-.eE";
		for (int i = 0; i < s.Length(); i++)
		{
			if (!allowed.Contains(s.Get(i)))
				return false;
		}
		return true;
	}

	protected static string ParseStringBody(DZS_TextReader r, out string error)
	{
		string result = "";
		while (true)
		{
			result += r.ReadStringRun();
			if (r.AtEnd())
			{
				error = "unterminated string";
				return "";
			}
			string c = r.Next();
			if (c == "\"")
				return result;
			string e = r.Next();
			if (e == "\"") result += "\"";
			else if (e == "\\") result += "\\";
			else if (e == "/") result += "/";
			else if (e == "b") result += DZS_Utf8.FromCodepoint(8);
			else if (e == "f") result += DZS_Utf8.FromCodepoint(12);
			else if (e == "n") result += "\n";
			else if (e == "r") result += "\r";
			else if (e == "t") result += "\t";
			else if (e == "u")
			{
				int cp = ReadHex4(r, error);
				if (error != "")
					return "";
				if (cp >= 55296 && cp < 56320)
				{
					string n1 = r.Next();
					string n2 = r.Next();
					if (n1 != "\\" || n2 != "u")
					{
						error = "bad surrogate";
						return "";
					}
					int lo = ReadHex4(r, error);
					if (error != "")
						return "";
					cp = 65536 + ((cp - 55296) << 10) + (lo - 56320);
				}
				if (cp == 0)
				{
					error = "null character";
					return "";
				}
				result += DZS_Utf8.FromCodepoint(cp);
			}
			else
			{
				error = "bad escape";
				return "";
			}
		}
		return result;
	}

	protected static int ReadHex4(DZS_TextReader r, out string error)
	{
		int v = 0;
		string digits = "0123456789abcdef";
		for (int i = 0; i < 4; i++)
		{
			string h = r.Next();
			h.ToLower();
			int d = digits.IndexOf(h);
			if (h == "" || d < 0)
			{
				error = "bad hex";
				return 0;
			}
			v = v * 16 + d;
		}
		return v;
	}
}

// DZS_Json.ToChunks over several frames: containers above 'deep' are written item by item with the budget checked
// between items, values from 'deep' down are written whole. The same chunks as ToChunks.
class DZS_JsonWriteSteps : Managed
{
	protected ref DZS_Json m_Root;
	protected bool m_Pretty;
	protected int m_Deep;
	protected ref DZS_TextWriter m_W = new DZS_TextWriter();
	protected ref array<DZS_Json> m_Open = new array<DZS_Json>();
	protected ref array<int> m_Next = new array<int>();
	protected ref array<string> m_Result;
	// values at m_Deep and below on one line each (a project's objects), the levels above indented
	protected bool m_OneLine;
	// the depth the root stands at in a larger file: a part written exactly as the whole file holds it (no final
	// line break then)
	protected int m_Base;

	void DZS_JsonWriteSteps(DZS_Json root, bool pretty, int deep, bool oneLine = false, int baseDepth = 0)
	{
		m_Root = root;
		m_Pretty = pretty;
		m_Deep = deep;
		m_OneLine = oneLine;
		m_Base = baseDepth;
		Enter(root);
	}

	// The whole text at once.
	static string Text(DZS_Json root, int deep, int baseDepth)
	{
		DZS_JsonWriteSteps w = new DZS_JsonWriteSteps(root, true, deep, true, baseDepth);
		w.Step(1000000);
		array<string> pieces = w.Result();
		string text = "";
		foreach (string piece : pieces)
			text += piece;
		return text;
	}

	array<string> Result()
	{
		return m_Result;
	}

	protected void Enter(DZS_Json v)
	{
		int depth = m_Open.Count() + m_Base;
		if (depth >= m_Deep || v.Count() == 0 || (v.m_Type != DZS_Json.ARR && v.m_Type != DZS_Json.OBJ))
		{
			if (m_OneLine && depth >= m_Deep && v.m_Line == "" && (v.m_Type == DZS_Json.OBJ || v.m_Type == DZS_Json.ARR))
			{
				DZS_TextWriter one = new DZS_TextWriter(1000000);
				v.Write(one, false, depth);
				array<string> parts = one.Finish();
				string line = "";
				foreach (string part : parts)
					line += part;
				v.m_Line = line;
			}
			v.Write(m_W, m_Pretty && !(m_OneLine && depth >= m_Deep), depth);
			return;
		}
		if (v.m_Type == DZS_Json.ARR)
			m_W.Append("[");
		else
			m_W.Append("{");
		m_Open.Insert(v);
		m_Next.Insert(0);
	}

	// Writes until about ms milliseconds are used; true when the text is complete (Result).
	bool Step(float ms)
	{
		if (m_Result)
			return true;
		int t0 = TickCount(0);
		while (m_Open.Count() > 0)
		{
			if (DZS_Job.Over(t0, ms))
				return false;
			int top = m_Open.Count() - 1;
			DZS_Json n = m_Open[top];
			int i = m_Next[top];
			if (i >= n.Count())
			{
				if (m_Pretty)
					m_W.Append("\n" + DZS_Json.Indent(top + m_Base));
				if (n.m_Type == DZS_Json.ARR)
					m_W.Append("]");
				else
					m_W.Append("}");
				m_Open.Remove(top);
				m_Next.Remove(top);
				continue;
			}
			m_Next[top] = i + 1;
			if (i > 0)
				m_W.Append(",");
			if (m_Pretty)
				m_W.Append("\n" + DZS_Json.Indent(top + 1 + m_Base));
			DZS_Json item;
			if (n.m_Type == DZS_Json.ARR)
				item = n.At(i);
			else
			{
				string key = n.m_Keys[i];
				DZS_Json.WriteString(m_W, key);
				if (m_Pretty)
					m_W.Append(": ");
				else
					m_W.Append(":");
				item = n.m_Map.Get(key);
			}
			Enter(item);
		}
		if (m_Pretty && m_Base == 0)
			m_W.Append("\n");
		m_Result = m_W.Finish();
		return true;
	}
}
