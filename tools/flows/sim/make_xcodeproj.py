#!/usr/bin/env python3
# SculptForge - open source digital sculpting
# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes FlowUITests.xcodeproj (a UI-test bundle + the empty host app it needs) next to this script, for `xcodebuild test`.

  make_xcodeproj.py [OUT_DIR]      OUT_DIR defaults to this folder; no Xcode project is kept in the repo, it is generated on the Mac.
"""
import os
import sys

IDS = {}


def uid(name):  # stable 24-hex ids
    if name not in IDS:
        IDS[name] = "%024X" % (0xA1F10000 + len(IDS) + 1)
    return IDS[name]


def main(out):
    team_bundle = "app.sculptforge.flowtests"
    host_bundle = "app.sculptforge.flowhost"
    proj = os.path.join(out, "FlowUITests.xcodeproj")
    os.makedirs(os.path.join(proj, "xcshareddata", "xcschemes"), exist_ok=True)
    u = uid
    common = {
        "SDKROOT": "iphoneos", "IPHONEOS_DEPLOYMENT_TARGET": "17.0", "SWIFT_VERSION": "5.0", "CODE_SIGNING_ALLOWED": "NO",
        "CODE_SIGN_STYLE": "Manual", "TARGETED_DEVICE_FAMILY": "2", "GENERATE_INFOPLIST_FILE": "YES", "SUPPORTED_PLATFORMS": '"iphonesimulator iphoneos"',
    }

    def settings(d):
        return "{\n" + "".join(f"\t\t\t\t{k} = {v};\n" for k, v in sorted(d.items())) + "\t\t\t}"

    host_set = dict(common, PRODUCT_BUNDLE_IDENTIFIER=host_bundle, PRODUCT_NAME='"$(TARGET_NAME)"', INFOPLIST_KEY_UILaunchScreen_Generation="YES",
                    INFOPLIST_KEY_UIApplicationSupportsIndirectInputEvents="YES")
    test_set = dict(common, PRODUCT_BUNDLE_IDENTIFIER=team_bundle, PRODUCT_NAME='"$(TARGET_NAME)"', TEST_TARGET_NAME="FlowHost")
    text = f"""// !$*UTF8*$!
{{
	archiveVersion = 1;
	classes = {{
	}};
	objectVersion = 56;
	objects = {{
/* Begin PBXBuildFile section */
		{u('bf_host_src')} = {{isa = PBXBuildFile; fileRef = {u('fr_host_src')}; }};
		{u('bf_test_src')} = {{isa = PBXBuildFile; fileRef = {u('fr_test_src')}; }};
/* End PBXBuildFile section */
/* Begin PBXContainerItemProxy section */
		{u('proxy')} = {{
			isa = PBXContainerItemProxy;
			containerPortal = {u('project')};
			proxyType = 1;
			remoteGlobalIDString = {u('t_host')};
			remoteInfo = FlowHost;
		}};
/* End PBXContainerItemProxy section */
/* Begin PBXFileReference section */
		{u('fr_host_src')} = {{isa = PBXFileReference; lastKnownFileType = sourcecode.swift; path = AppDelegate.swift; sourceTree = "<group>"; }};
		{u('fr_test_src')} = {{isa = PBXFileReference; lastKnownFileType = sourcecode.swift; path = FlowUITests.swift; sourceTree = SOURCE_ROOT; }};
		{u('fr_host_app')} = {{isa = PBXFileReference; explicitFileType = wrapper.application; includeInIndex = 0; path = FlowHost.app; sourceTree = BUILT_PRODUCTS_DIR; }};
		{u('fr_test_bundle')} = {{isa = PBXFileReference; explicitFileType = wrapper.cfbundle; includeInIndex = 0; path = FlowUITests.xctest; sourceTree = BUILT_PRODUCTS_DIR; }};
/* End PBXFileReference section */
/* Begin PBXFrameworksBuildPhase section */
		{u('fw_host')} = {{isa = PBXFrameworksBuildPhase; buildActionMask = 2147483647; files = (); runOnlyForDeploymentPostprocessing = 0; }};
		{u('fw_test')} = {{isa = PBXFrameworksBuildPhase; buildActionMask = 2147483647; files = (); runOnlyForDeploymentPostprocessing = 0; }};
/* End PBXFrameworksBuildPhase section */
/* Begin PBXGroup section */
		{u('g_main')} = {{
			isa = PBXGroup;
			children = ({u('g_host')}, {u('fr_test_src')}, {u('g_products')});
			sourceTree = "<group>";
		}};
		{u('g_host')} = {{
			isa = PBXGroup;
			children = ({u('fr_host_src')});
			path = host;
			sourceTree = "<group>";
		}};
		{u('g_products')} = {{
			isa = PBXGroup;
			children = ({u('fr_host_app')}, {u('fr_test_bundle')});
			name = Products;
			sourceTree = "<group>";
		}};
/* End PBXGroup section */
/* Begin PBXNativeTarget section */
		{u('t_host')} = {{
			isa = PBXNativeTarget;
			buildConfigurationList = {u('cl_host')};
			buildPhases = ({u('sp_host')}, {u('fw_host')});
			buildRules = ();
			dependencies = ();
			name = FlowHost;
			productName = FlowHost;
			productReference = {u('fr_host_app')};
			productType = "com.apple.product-type.application";
		}};
		{u('t_test')} = {{
			isa = PBXNativeTarget;
			buildConfigurationList = {u('cl_test')};
			buildPhases = ({u('sp_test')}, {u('fw_test')});
			buildRules = ();
			dependencies = ({u('dep')});
			name = FlowUITests;
			productName = FlowUITests;
			productReference = {u('fr_test_bundle')};
			productType = "com.apple.product-type.bundle.ui-testing";
		}};
/* End PBXNativeTarget section */
/* Begin PBXProject section */
		{u('project')} = {{
			isa = PBXProject;
			attributes = {{
				BuildIndependentTargetsInParallel = 1;
				LastUpgradeCheck = 1600;
				TargetAttributes = {{
					{u('t_host')} = {{CreatedOnToolsVersion = 16.0; }};
					{u('t_test')} = {{CreatedOnToolsVersion = 16.0; TestTargetID = {u('t_host')}; }};
				}};
			}};
			buildConfigurationList = {u('cl_proj')};
			compatibilityVersion = "Xcode 14.0";
			developmentRegion = en;
			hasScannedForEncodings = 0;
			knownRegions = (en, Base);
			mainGroup = {u('g_main')};
			productRefGroup = {u('g_products')};
			projectDirPath = "";
			projectRoot = "";
			targets = ({u('t_host')}, {u('t_test')});
		}};
/* End PBXProject section */
/* Begin PBXSourcesBuildPhase section */
		{u('sp_host')} = {{isa = PBXSourcesBuildPhase; buildActionMask = 2147483647; files = ({u('bf_host_src')}); runOnlyForDeploymentPostprocessing = 0; }};
		{u('sp_test')} = {{isa = PBXSourcesBuildPhase; buildActionMask = 2147483647; files = ({u('bf_test_src')}); runOnlyForDeploymentPostprocessing = 0; }};
/* End PBXSourcesBuildPhase section */
/* Begin PBXTargetDependency section */
		{u('dep')} = {{isa = PBXTargetDependency; target = {u('t_host')}; targetProxy = {u('proxy')}; }};
/* End PBXTargetDependency section */
/* Begin XCBuildConfiguration section */
		{u('bc_proj')} = {{isa = XCBuildConfiguration; buildSettings = {settings(common)}; name = Debug; }};
		{u('bc_host')} = {{isa = XCBuildConfiguration; buildSettings = {settings(host_set)}; name = Debug; }};
		{u('bc_test')} = {{isa = XCBuildConfiguration; buildSettings = {settings(test_set)}; name = Debug; }};
/* End XCBuildConfiguration section */
/* Begin XCConfigurationList section */
		{u('cl_proj')} = {{isa = XCConfigurationList; buildConfigurations = ({u('bc_proj')}); defaultConfigurationIsVisible = 0; defaultConfigurationName = Debug; }};
		{u('cl_host')} = {{isa = XCConfigurationList; buildConfigurations = ({u('bc_host')}); defaultConfigurationIsVisible = 0; defaultConfigurationName = Debug; }};
		{u('cl_test')} = {{isa = XCConfigurationList; buildConfigurations = ({u('bc_test')}); defaultConfigurationIsVisible = 0; defaultConfigurationName = Debug; }};
/* End XCConfigurationList section */
	}};
	rootObject = {u('project')};
}}
"""
    with open(os.path.join(proj, "project.pbxproj"), "w") as f:
        f.write(text)
    scheme = f"""<?xml version="1.0" encoding="UTF-8"?>
<Scheme LastUpgradeVersion = "1600" version = "1.7">
   <BuildAction parallelizeBuildables = "YES" buildImplicitDependencies = "YES">
      <BuildActionEntries>
         <BuildActionEntry buildForTesting = "YES" buildForRunning = "YES" buildForProfiling = "NO" buildForArchiving = "NO" buildForAnalyzing = "NO">
            <BuildableReference BuildableIdentifier = "primary" BlueprintIdentifier = "{u('t_host')}" BuildableName = "FlowHost.app" BlueprintName = "FlowHost" ReferencedContainer = "container:FlowUITests.xcodeproj"/>
         </BuildActionEntry>
         <BuildActionEntry buildForTesting = "YES" buildForRunning = "NO" buildForProfiling = "NO" buildForArchiving = "NO" buildForAnalyzing = "NO">
            <BuildableReference BuildableIdentifier = "primary" BlueprintIdentifier = "{u('t_test')}" BuildableName = "FlowUITests.xctest" BlueprintName = "FlowUITests" ReferencedContainer = "container:FlowUITests.xcodeproj"/>
         </BuildActionEntry>
      </BuildActionEntries>
   </BuildAction>
   <TestAction buildConfiguration = "Debug" selectedDebuggerIdentifier = "Xcode.DebuggerFoundation.Debugger.LLDB" selectedLauncherIdentifier = "Xcode.DebuggerFoundation.Launcher.LLDB" shouldUseLaunchSchemeArgsEnv = "YES">
      <Testables>
         <TestableReference skipped = "NO">
            <BuildableReference BuildableIdentifier = "primary" BlueprintIdentifier = "{u('t_test')}" BuildableName = "FlowUITests.xctest" BlueprintName = "FlowUITests" ReferencedContainer = "container:FlowUITests.xcodeproj"/>
         </TestableReference>
      </Testables>
   </TestAction>
   <LaunchAction buildConfiguration = "Debug" selectedDebuggerIdentifier = "Xcode.DebuggerFoundation.Debugger.LLDB" selectedLauncherIdentifier = "Xcode.DebuggerFoundation.Launcher.LLDB" launchStyle = "0" useCustomWorkingDirectory = "NO" ignoresPersistentStateOnLaunch = "NO" debugDocumentVersioning = "YES" debugServiceExtension = "internal" allowLocationSimulation = "YES">
      <BuildableProductRunnable runnableDebuggingMode = "0">
         <BuildableReference BuildableIdentifier = "primary" BlueprintIdentifier = "{u('t_host')}" BuildableName = "FlowHost.app" BlueprintName = "FlowHost" ReferencedContainer = "container:FlowUITests.xcodeproj"/>
      </BuildableProductRunnable>
   </LaunchAction>
</Scheme>
"""
    with open(os.path.join(proj, "xcshareddata", "xcschemes", "FlowUITests.xcscheme"), "w") as f:
        f.write(scheme)
    print(proj)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.abspath(__file__))))
