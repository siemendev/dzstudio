// Crashes and script errors of earlier runs, read from the game's own crash logs ($profile:crash_*.log, one per run,
// an entry per script exception, compile failure or crash) at the first start with telemetry on, and reported once
// each. Only entries of runs with this mod loaded count, and of a script exception only when a frame is in our code.
// What is sent: the kind of failure, its reason, class, function and our frames; never paths, mods or parameters.
class DZS_CrashEntry : Managed
{
	string m_Type;
	string m_Reason;
	string m_Class;
	string m_Function;
	ref array<string> m_Frames = new array<string>();
	bool m_Ours;
	int m_Count = 1;

	string Signature()
	{
		string top = "";
		if (m_Frames.Count() > 0)
			top = m_Frames[0];
		return m_Type + "|" + m_Reason + "|" + m_Class + "|" + m_Function + "|" + top;
	}
}

class DZS_CrashReports
{
	static const string STATE = "$profile:dzstudio\\crash-reports.txt";
	static const string ENTRY_LINE = "------------------------------------";
	// the newest logs looked at, the entries reported per start, the lines read per log (a script error every frame
	// fills a log fast)
	static const int LOGS = 10;
	static const int REPORTS = 20;
	static const int LINES = 20000;
	static const int FRAMES = 8;

	static void Check()
	{
		map<string, int> seen = new map<string, int>();
		bool first = !ReadState(seen);
		array<string> logs = Logs();
		map<string, int> now = new map<string, int>();
		array<ref DZS_CrashEntry> found = new array<ref DZS_CrashEntry>();
		map<string, DZS_CrashEntry> bySig = new map<string, DZS_CrashEntry>();
		foreach (string name : logs)
		{
			array<ref DZS_CrashEntry> entries = Parse("$profile:" + name);
			now.Set(name, entries.Count());
			int had = 0;
			seen.Find(name, had);
			if (first)
				continue;
			for (int i = had; i < entries.Count(); i++)
			{
				DZS_CrashEntry e = entries[i];
				if (!e.m_Ours)
					continue;
				string sig = e.Signature();
				DZS_CrashEntry same = bySig.Get(sig);
				if (same)
				{
					same.m_Count++;
					continue;
				}
				found.Insert(e);
				bySig.Set(sig, e);
			}
		}
		WriteState(now);
		int sent = 0;
		foreach (DZS_CrashEntry r : found)
		{
			if (sent >= REPORTS)
				break;
			DZS_Telemetry.Crash(Fields(r));
			sent++;
		}
		DZS_Log.Info("crash reports: " + logs.Count() + " log(s), " + found.Count() + " new failure(s) of ours, " + sent + " reported" + FirstNote(first));
	}

	protected static string FirstNote(bool first)
	{
		if (first)
			return " (first look: earlier logs only noted)";
		return "";
	}

	protected static string Fields(DZS_CrashEntry e)
	{
		string f = "\"type\":\"" + e.m_Type + "\",\"reason\":\"" + DZS_Json.Escaped(e.m_Reason) + "\"";
		if (e.m_Class != "")
			f += ",\"class\":\"" + DZS_Json.Escaped(e.m_Class) + "\"";
		if (e.m_Function != "")
			f += ",\"function\":\"" + DZS_Json.Escaped(e.m_Function) + "\"";
		f += ",\"count\":" + e.m_Count + ",\"frames\":[";
		for (int i = 0; i < e.m_Frames.Count(); i++)
		{
			if (i > 0)
				f += ",";
			f += "\"" + DZS_Json.Escaped(e.m_Frames[i]) + "\"";
		}
		return f + "]";
	}

	// The newest crash logs of the profile, oldest first (their names carry the run's start time).
	protected static array<string> Logs()
	{
		array<string> names = new array<string>();
		string name;
		FileAttr attr;
		FindFileHandle h = FindFile("$profile:crash_*.log", name, attr, FindFileFlags.DIRECTORIES);
		if (h)
		{
			while (true)
			{
				if (name != "")
					names.Insert(name);
				if (!FindNextFile(h, name, attr))
					break;
			}
			CloseFindFile(h);
		}
		names.Sort();
		while (names.Count() > LOGS)
			names.RemoveOrdered(0);
		return names;
	}

	protected static array<ref DZS_CrashEntry> Parse(string path)
	{
		array<ref DZS_CrashEntry> entries = new array<ref DZS_CrashEntry>();
		FileHandle fh = OpenFile(path, FileMode.READ);
		if (!fh)
			return entries;
		DZS_CrashEntry e = null;
		int lineNo = 0;
		bool stack = false;
		string line;
		while (FGets(fh, line) >= 0 && lineNo < LINES)
		{
			lineNo++;
			line = line.Trim();
			if (line == ENTRY_LINE)
			{
				e = new DZS_CrashEntry();
				entries.Insert(e);
				stack = false;
				continue;
			}
			if (!e || line == "")
				continue;
			string low = line;
			low.ToLower();
			if (e.m_Type == "")
			{
				// the first line of an entry is its date, the second what happened
				if (line == "Virtual Machine Exception")
					e.m_Type = "script";
				else if (line == "Unhandled exception")
					e.m_Type = "crash";
				else if (line.IndexOf("Can't compile") == 0)
				{
					e.m_Type = "compile";
					e.m_Reason = Cut(line, 300);
				}
				continue;
			}
			if (line.IndexOf("CLI params:") == 0)
			{
				if (low.Contains("dzstudio") && (e.m_Type == "crash" || e.m_Frames.Count() > 0))
					e.m_Ours = true;
				stack = false;
				continue;
			}
			if (line.IndexOf("Reason:") == 0)
			{
				e.m_Reason = Cut(Reason(line.Substring(7, line.Length() - 7).Trim()), 300);
				continue;
			}
			if (line.IndexOf("Class:") == 0)
			{
				e.m_Class = Unquote(line.Substring(6, line.Length() - 6).Trim());
				continue;
			}
			if (line.IndexOf("Function:") == 0)
			{
				e.m_Function = Unquote(line.Substring(9, line.Length() - 9).Trim());
				continue;
			}
			if (line == "Stack trace:")
			{
				stack = true;
				continue;
			}
			// frames and compile errors of our scripts, never anything with a drive letter
			bool ourFrame = low.IndexOf("dzstudio/") == 0 && !line.Contains(":\\");
			if (ourFrame && (stack || e.m_Type == "compile") && e.m_Frames.Count() < FRAMES)
				e.m_Frames.Insert(Cut(line, 160));
		}
		CloseFile(fh);
		return entries;
	}

	// The exception code of a crash, without addresses; a script error's reason as it is.
	protected static string Reason(string r)
	{
		int at = r.IndexOf("Exception code: ");
		if (at < 0)
			return r;
		string code = r.Substring(at + 16, r.Length() - at - 16);
		int sp = code.IndexOf(" ");
		if (sp > 0)
			code = code.Substring(0, sp);
		return "exception " + code;
	}

	// the collector drops lines over 2 KiB
	protected static string Cut(string s, int n)
	{
		if (s.Length() <= n)
			return s;
		return s.Substring(0, n);
	}

	protected static string Unquote(string s)
	{
		if (s.Length() >= 2 && s.Get(0) == "'" && s.Get(s.Length() - 1) == "'")
			return s.Substring(1, s.Length() - 2);
		return s;
	}

	protected static bool ReadState(map<string, int> seen)
	{
		FileHandle fh = OpenFile(STATE, FileMode.READ);
		if (!fh)
			return false;
		string line;
		while (FGets(fh, line) >= 0)
		{
			int sp = line.IndexOf(" ");
			if (sp > 0)
				seen.Set(line.Substring(0, sp), line.Substring(sp + 1, line.Length() - sp - 1).ToInt());
		}
		CloseFile(fh);
		return true;
	}

	protected static void WriteState(map<string, int> now)
	{
		FileHandle fh = OpenFile(STATE, FileMode.WRITE);
		if (!fh)
			return;
		for (int i = 0; i < now.Count(); i++)
			FPrintln(fh, now.GetKey(i) + " " + now.GetElement(i));
		CloseFile(fh);
	}
}
