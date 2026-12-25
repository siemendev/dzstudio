// The figures of the Player spawns layer: at the spawn points within about a kilometre of the camera (the nearest 80)
// a survivor of the game in plain clothes, frozen: no simulation, no damage. A survivor made locally is never drawn
// and one made with its simulation off neither; a player entity is, and stays drawn when its simulation stops
// FREEZE_S after it was made (a local one with simulation hangs the game). Points on the same spot (rounded to the
// metre) share one figure (a stack). Made in slices of a few ms per frame; rays of the editor's tools pass through
// them (DZS_Scenery); they never belong to the project. A figure no longer wanted is parked under the map and placed
// again for the next point, like the cars of the Spawns layer.
class DZS_PSpawnFigure : Managed
{
	string m_Key;
	string m_Stack;
	string m_Cls;
	vector m_Pos;
	float m_A;
	EntityAI m_Obj;
}

class DZS_PSpawnFigures : Managed
{
	static const float RANGE_IN = 1000;
	static const float RANGE_OUT = 1100;
	static const int MAX = 80;
	static const int POOL_MAX = 80;
	static const float BUDGET_MS = 4;
	static const vector PARK = "0 -3000 0";
	static const float FREEZE_S = 1.5;
	// the box a figure is picked and framed by, in its own space
	static const vector BOX_MIN = "-0.35 0 -0.3";
	static const vector BOX_MAX = "0.35 1.85 0.3";

	ref map<string, ref DZS_PSpawnFigure> m_Built = new map<string, ref DZS_PSpawnFigure>();
	protected ref array<ref DZS_PSpawnFigure> m_Todo = new array<ref DZS_PSpawnFigure>();
	protected ref map<string, ref array<EntityAI>> m_Pool = new map<string, ref array<EntityAI>>();
	protected ref array<EntityAI> m_Parked = new array<EntityAI>();
	protected ref map<string, bool> m_Failed = new map<string, bool>();
	// figures made and not frozen yet, with the time to freeze them
	protected ref array<EntityAI> m_Thawed = new array<EntityAI>();
	protected ref array<float> m_FreezeAt = new array<float>();
	protected int m_Made;
	protected int m_Deleted;
	protected int m_Placed;
	protected float m_StepSlowest;
	protected bool m_Busy;

	static array<string> Classes()
	{
		array<string> r = {"SurvivorM_Mirek", "SurvivorF_Eva", "SurvivorM_Boris", "SurvivorF_Frida", "SurvivorM_Denis", "SurvivorF_Irena", "SurvivorM_Peter", "SurvivorF_Linda"};
		return r;
	}

	// One plain outfit per figure class, like a fresh spawn wears.
	static array<string> Outfit(int variant)
	{
		array<string> tops = {"TShirt_Red", "TShirt_Grey", "TShirt_Green", "TShirt_Blue", "TShirt_Beige", "TShirt_OrangeWhiteStripes", "TShirt_White", "TShirt_Black"};
		array<string> legs = {"Jeans_Blue", "CanvasPantsMidi_Beige", "TrackSuitPants_Blue", "Jeans_Grey", "CanvasPantsMidi_Grey", "TrackSuitPants_Black", "Jeans_Brown", "Jeans_BlueDark"};
		array<string> feet = {"AthleticShoes_Black", "AthleticShoes_Blue", "Sneakers_White", "AthleticShoes_Grey", "Sneakers_Gray", "AthleticShoes_Brown", "Sneakers_Black", "Sneakers_Red"};
		int v = variant % tops.Count();
		array<string> r = {tops[v], legs[v], feet[v]};
		return r;
	}

	bool Failed(string cls) { return m_Failed.Contains(cls); }

	DZS_PSpawnFigure Of(string stack) { return m_Built.Get(stack); }

	int Count() { return m_Built.Count(); }

	int Waiting() { return m_Todo.Count(); }

	string Numbers()
	{
		return m_Built.Count().ToString() + " shown, " + m_Parked.Count() + " parked, " + m_Made + " made, " + m_Deleted + " deleted";
	}

	// The figures wanted now, nearest first: what stands and is not wanted is parked, the rest comes in the next slices.
	void Plan(array<ref DZS_PSpawnFigure> want)
	{
		map<string, string> keys = new map<string, string>();
		foreach (DZS_PSpawnFigure w : want)
			keys.Set(w.m_Stack, w.m_Key);
		array<string> gone = new array<string>();
		foreach (string sk, DZS_PSpawnFigure f : m_Built)
		{
			if (keys.Get(sk) != f.m_Key)
				gone.Insert(sk);
		}
		foreach (string g : gone)
		{
			Park(m_Built.Get(g));
			m_Built.Remove(g);
		}
		m_Todo.Clear();
		foreach (DZS_PSpawnFigure n : want)
		{
			if (!m_Built.Contains(n.m_Stack) && !m_Failed.Contains(n.m_Cls))
				m_Todo.Insert(n);
		}
	}

	protected void Park(DZS_PSpawnFigure f)
	{
		if (!f.m_Obj)
			return;
		DZS_Scenery.Remove(f.m_Obj);
		f.m_Obj.SetPosition(PARK);
		array<EntityAI> list = m_Pool.Get(f.m_Cls);
		if (!list)
		{
			list = new array<EntityAI>();
			m_Pool.Set(f.m_Cls, list);
		}
		list.Insert(f.m_Obj);
		m_Parked.Insert(f.m_Obj);
		while (m_Parked.Count() > POOL_MAX)
		{
			EntityAI oldest = m_Parked[0];
			m_Parked.Remove(0);
			foreach (string cls, array<EntityAI> l : m_Pool)
			{
				int at = l.Find(oldest);
				if (at >= 0)
					l.Remove(at);
			}
			Delete(oldest);
		}
	}

	protected void Delete(EntityAI o)
	{
		if (!o)
			return;
		GetGame().ObjectDelete(o);
		m_Deleted++;
	}

	protected float Ms(int t0)
	{
		return (TickCount(0) - t0) / 10000.0;
	}

	// The first survivor of a game start makes the game load what all of them share, a good second in one piece: done
	// when a map starts (DZS_MapStart.Leaving). The models and clothes themselves it reads in the background.
	static void Warm()
	{
		int t0 = TickCount(0);
		GetGame().PreloadObject(Classes()[0], 10);
		DZS_Log.Info("pspawns: survivors loaded in " + ((TickCount(0) - t0) / 10000) + " ms");
	}

	protected static const float PRELOAD_S = 15;
	protected static bool s_Ready;
	protected float m_PreloadFrom = -1;

	protected bool Ready()
	{
		if (s_Ready)
			return true;
		float now = GetGame().GetTickTime();
		if (m_PreloadFrom < 0)
			m_PreloadFrom = now;
		int left = 0;
		array<string> classes = Classes();
		for (int i = 0; i < classes.Count(); i++)
		{
			if (!GetGame().PreloadObject(classes[i], 10))
				left++;
			array<string> outfit = Outfit(i);
			foreach (string item : outfit)
			{
				if (!GetGame().PreloadObject(item, 10))
					left++;
			}
		}
		if (left > 0 && now - m_PreloadFrom < PRELOAD_S)
			return false;
		s_Ready = true;
		DZS_Log.Info("pspawns: models read ahead in " + DZS_Num.Fixed(now - m_PreloadFrom, 2) + " s, " + left + " left");
		return true;
	}

	// One slice: new figures, at least one per frame while any wait.
	void Step()
	{
		Freeze();
		if (m_Todo.Count() > 0 && !Ready())
			return;
		if (m_Todo.Count() == 0)
		{
			if (m_Busy)
			{
				m_Busy = false;
				DZS_Log.Info("pspawns: figures " + m_Placed + " placed, slowest slice " + m_StepSlowest + " ms; " + Numbers());
				m_Placed = 0;
				m_StepSlowest = 0;
			}
			return;
		}
		m_Busy = true;
		int t0 = TickCount(0);
		int done = 0;
		while (m_Todo.Count() > 0 && (done == 0 || Ms(t0) < BUDGET_MS))
		{
			DZS_PSpawnFigure f = m_Todo[0];
			m_Todo.Remove(0);
			if (Place(f))
			{
				m_Built.Set(f.m_Stack, f);
				m_Placed++;
			}
			done++;
		}
		m_StepSlowest = Math.Max(m_StepSlowest, Ms(t0));
	}

	protected bool Place(DZS_PSpawnFigure f)
	{
		array<EntityAI> list = m_Pool.Get(f.m_Cls);
		if (list && list.Count() > 0)
		{
			EntityAI o = list[list.Count() - 1];
			list.Remove(list.Count() - 1);
			int at = m_Parked.Find(o);
			if (at >= 0)
				m_Parked.Remove(at);
			if (o)
			{
				o.SetPosition(f.m_Pos);
				o.SetOrientation(Vector(f.m_A, 0, 0));
				f.m_Obj = o;
				DZS_Scenery.Add(o);
				return true;
			}
		}
		return Make(f);
	}

	protected void Freeze()
	{
		float now = GetGame().GetTickTime();
		for (int i = m_Thawed.Count() - 1; i >= 0; i--)
		{
			if (m_Thawed[i] && now < m_FreezeAt[i])
				continue;
			// its physics body stays: a player entity without one crashes the game in SetPosition
			if (m_Thawed[i])
				m_Thawed[i].DisableSimulation(true);
			m_Thawed.Remove(i);
			m_FreezeAt.Remove(i);
		}
	}

	protected bool Make(DZS_PSpawnFigure f)
	{
		Entity o = GetGame().CreatePlayer(null, f.m_Cls, f.m_Pos, 0, "NONE");
		EntityAI man = EntityAI.Cast(o);
		if (!man)
		{
			if (o)
				GetGame().ObjectDelete(o);
			m_Failed.Set(f.m_Cls, true);
			DZS_Log.Warn("pspawns: no figure of class " + f.m_Cls);
			return false;
		}
		m_Made++;
		man.SetPosition(f.m_Pos);
		man.SetOrientation(Vector(f.m_A, 0, 0));
		array<string> outfit = Outfit(Classes().Find(f.m_Cls));
		foreach (string item : outfit)
			man.GetInventory().CreateAttachment(item);
		man.SetAllowDamage(false);
		m_Thawed.Insert(man);
		m_FreezeAt.Insert(GetGame().GetTickTime() + FREEZE_S);
		f.m_Obj = man;
		DZS_Scenery.Add(man);
		return true;
	}

	// The figure whose box the ray meets first, with the distance along the ray; "" for none.
	string Under(vector from, vector dir, out float dist)
	{
		string best = "";
		dist = 1e9;
		foreach (string sk, DZS_PSpawnFigure f : m_Built)
		{
			if (!f.m_Obj)
				continue;
			float t;
			if (RayBox(from, dir, f, t) && t < dist)
			{
				dist = t;
				best = sk;
			}
		}
		return best;
	}

	protected static bool RayBox(vector from, vector dir, DZS_PSpawnFigure f, out float t)
	{
		vector lf = f.m_Obj.WorldToModel(from);
		vector ld = f.m_Obj.WorldToModel(from + dir) - lf;
		float t0 = 0;
		float t1 = 1e9;
		for (int k = 0; k < 3; k++)
		{
			if (Math.AbsFloat(ld[k]) < 0.000001)
			{
				if (lf[k] < BOX_MIN[k] || lf[k] > BOX_MAX[k])
					return false;
				continue;
			}
			float a = (BOX_MIN[k] - lf[k]) / ld[k];
			float b = (BOX_MAX[k] - lf[k]) / ld[k];
			if (a > b)
			{
				float sw = a;
				a = b;
				b = sw;
			}
			t0 = Math.Max(t0, a);
			t1 = Math.Min(t1, b);
			if (t0 > t1)
				return false;
		}
		t = t0;
		return true;
	}

	// The eight corners of a figure's box in the world (bit 0 = x, 1 = y, 2 = z).
	static void Corners(DZS_PSpawnFigure f, array<vector> into)
	{
		into.Clear();
		for (int i = 0; i < 8; i++)
		{
			float x = BOX_MIN[0];
			float y = BOX_MIN[1];
			float z = BOX_MIN[2];
			if ((i & 1) != 0)
				x = BOX_MAX[0];
			if ((i & 2) != 0)
				y = BOX_MAX[1];
			if ((i & 4) != 0)
				z = BOX_MAX[2];
			into.Insert(f.m_Obj.ModelToWorld(Vector(x, y, z)));
		}
	}

	// Moves a figure while its point is dragged (the plan places it anew afterwards).
	void Carry(string stack, vector pos)
	{
		DZS_PSpawnFigure f = m_Built.Get(stack);
		if (f && f.m_Obj)
			f.m_Obj.SetPosition(pos);
	}

	// The figure of a stack parked, so the next plan places it anew (it was carried away by a drag).
	void Drop(string stack)
	{
		DZS_PSpawnFigure f = m_Built.Get(stack);
		if (!f)
			return;
		Park(f);
		m_Built.Remove(stack);
	}

	void ParkAll()
	{
		foreach (string sk, DZS_PSpawnFigure f : m_Built)
			Park(f);
		m_Built.Clear();
		m_Todo.Clear();
	}

	void Clear()
	{
		ParkAll();
		foreach (EntityAI o : m_Parked)
			Delete(o);
		m_Parked.Clear();
		m_Pool.Clear();
	}
}
