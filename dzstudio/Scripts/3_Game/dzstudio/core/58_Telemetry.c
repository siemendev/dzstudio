// Anonymous performance reports to a telemetry collector a plugin names (SetTarget): frames the editor held up and
// long waits, one JSON line each, sent in batches. Nothing about the user, the project or its content; a code drawn
// at every start ties the lines of one run together. Off with the setting core.telemetry; -dzsTelemetryUrl=URL sends
// elsewhere (an empty value sends nothing).
class DZS_TelemetryCall : RestCallback
{
	override void OnSuccess(string data, int dataSize)
	{
		DZS_Telemetry.Answered("");
	}

	override void OnError(int errorCode)
	{
		DZS_Telemetry.Answered("error " + errorCode);
	}

	override void OnTimeout()
	{
		DZS_Telemetry.Answered("timeout");
	}
}

class DZS_Telemetry
{
	// what counts as a hitch worth reporting; the log notes every frame from 100 ms (DZS_Kernel.HITCH_TICKS)
	static const int HITCH_MS = 500;
	// waits for a job worth reporting
	static const float WAIT_S = 2;
	static const float SEND_AFTER = 30;
	static const int BATCH_LINES = 50;
	// a run that keeps hitching (a very weak machine) stops reporting here
	static const int RUN_LINES = 500;

	protected static ref array<string> s_Lines;
	protected static float s_Age;
	protected static int s_Queued;
	protected static bool s_Sending;
	protected static ref DZS_TelemetryCall s_Call;
	protected static RestContext s_Ctx;
	protected static string s_Base;
	protected static string s_Path;
	protected static string s_Session;
	protected static int s_Failed;
	protected static bool s_CrashesRead;

	static bool On()
	{
		if (!Target())
			return false;
		DZS_Kernel k = DZS_Kernel.Get();
		return k && k.GetSettings() && k.GetSettings().GetBool("core.telemetry", true);
	}

	// Where the reports go, as https://host/path; the launch parameter wins.
	static void SetTarget(string url)
	{
		string arg;
		if (GetCLIParam("dzsTelemetryUrl", arg))
			url = arg;
		s_Ctx = null;
		int at = -1;
		if (url.Length() > 8)
			at = url.IndexOfFrom(8, "/");
		if (at < 0)
		{
			s_Base = "";
			s_Path = "";
			return;
		}
		s_Base = url.Substring(0, at);
		s_Path = url.Substring(at, url.Length() - at);
		DZS_Log.Info("telemetry: reports go to " + url);
	}

	protected static bool Target()
	{
		return s_Base != "";
	}

	// A frame (or an action in it) that held the editor up: where the time went.
	static void Hitch(string where, int ms)
	{
		if (ms < HITCH_MS)
			return;
		Add("hitch", "\"where\":\"" + DZS_Json.Escaped(where) + "\",\"ms\":" + ms);
	}

	// A job the user waited for: what it did, how long it took, how much of it was work.
	static void Wait(string what, float waitedS, float workMs, int frames)
	{
		if (waitedS < WAIT_S)
			return;
		// whole numbers: DZS_Num writes the decimal comma of a German system, which is no JSON
		int tenths = Math.Round(waitedS * 10);
		int work = Math.Round(workMs);
		string f = "\"what\":\"" + DZS_Json.Escaped(what) + "\",\"waitedMs\":" + (tenths * 100);
		f += ",\"workMs\":" + work + ",\"frames\":" + frames;
		Add("wait", f);
	}

	protected static void Add(string kind, string fields)
	{
		if (s_Queued >= RUN_LINES || !On())
			return;
		if (!s_Lines)
			s_Lines = new array<string>();
		if (s_Session == "")
			s_Session = DZS_Random.Code(10);
		string line = "{\"kind\":\"" + kind + "\",\"v\":\"" + DZS_Version.Get() + "\",\"run\":\"" + s_Session + "\"";
		DZS_Kernel k = DZS_Kernel.Get();
		if (k)
			line += ",\"map\":\"" + DZS_Json.Escaped(k.GetWorld()) + "\"";
		line += "," + fields + "}";
		s_Lines.Insert(line);
		s_Queued++;
	}

	// A crash or script error of an earlier run (DZS_CrashReports): what the game's crash log says about it.
	static void Crash(string fields)
	{
		Add("crash", fields);
	}

	// From the kernel, once per frame: a batch goes when it is full or its oldest line waited long enough.
	static void Update(float dt)
	{
		if (!s_CrashesRead && On())
		{
			s_CrashesRead = true;
			DZS_CrashReports.Check();
		}
		if (!s_Lines || s_Lines.Count() == 0 || s_Sending)
			return;
		s_Age += dt;
		if (s_Age < SEND_AFTER && s_Lines.Count() < BATCH_LINES)
			return;
		Send();
	}

	protected static void Send()
	{
		if (!Target())
		{
			s_Lines.Clear();
			return;
		}
		if (!s_Ctx)
		{
			RestApi api = GetRestApi();
			if (!api)
				api = CreateRestApi();
			if (!api)
				return;
			s_Ctx = api.GetRestContext(s_Base);
		}
		int n = Math.Min(s_Lines.Count(), BATCH_LINES);
		string body = "";
		for (int i = 0; i < n; i++)
			body += s_Lines[i] + "\n";
		for (int j = 0; j < n; j++)
			s_Lines.Remove(0);
		s_Age = 0;
		s_Sending = true;
		s_Call = new DZS_TelemetryCall();
		s_Ctx.POST(s_Call, s_Path, body);
	}

	static void Answered(string err)
	{
		s_Sending = false;
		if (err == "")
			return;
		// the collector is away: what was in the batch is gone, and after a few failures the run stops trying
		s_Failed++;
		DZS_Log.Info("telemetry: batch not delivered (" + err + ")");
		if (s_Failed >= 3)
			s_Base = "";
	}
}
