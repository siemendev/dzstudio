// Where a project's server runs: on a console (the default, also every project without the field) or on a PC, where
// mods are loaded. The project field "target" holds "pc" for a PC project and is changed by an operation like every
// project field, so it is undoable, saved with the project part and shared when editing together.
class DZS_Target
{
	static const string FIELD = "target";
	static const string PC = "pc";

	static bool IsPc(DZS_Instance inst)
	{
		if (!inst || !inst.Has(DZS_PROJECT_ID))
			return false;
		string v;
		inst.GetField(DZS_PROJECT_ID, FIELD, v);
		return v == PC;
	}
}
