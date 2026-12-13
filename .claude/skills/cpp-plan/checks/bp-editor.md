# Check: Blueprint / editor impact

Do not stop at C++. If the change touches a BP-facing surface or needs assets, plan the editor-side work too.

## Investigate
- `BlueprintCallable` / `BlueprintImplementableEvent` / `BlueprintNativeEvent` / `BlueprintReadOnly` members on the classes you plan to touch.
- BP / `WBP_` / `ABP_` / `GA_` / `GE_` / `DA_` assets that inherit or reference them, and graph nodes a signature change would break.
- Assets the C++ expects to be assigned (`TSubclassOf`, `TSoftObjectPtr`, `UInputAction*`, `UInputMappingContext*`) — who assigns them, in which BP/DataAsset.
- Project settings the feature needs (GameMode override, default map, input settings, collision channels, GameplayTag sources).

## Tools, in order
1. unreal-mcp: `list_toolsets` → `describe_toolset` → `call_tool` (asset queries, Blueprint inspection).
2. No MCP connection → Glob for `.uasset` paths under `Content/` and grep the C++ exposure points; state plainly in the guide what could not be inspected.

Never guess an asset path. Ask the tools for narrow results.

## Output (direction only)
Which assets, in what order, under which `Content/BaseFPS/...` folder, with which prefix (`Docs/Conventions.md`), and whether unreal-mcp can do it or it needs a manual editor step (written as click-by-click steps for the user).
