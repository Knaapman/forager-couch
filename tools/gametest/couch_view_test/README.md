# Camera and island map simulation

Run `tools\gametest\couch_view_test\run.cmd` from the extracted source tree using Windows and Visual Studio x86 C++ build tools. It runs the production map and camera code against synthetic actors, camera ports and owned land. The test checks player bounds, camera fallback, split transitions, independent pins, menu suppression and return to one view. The suite also checks warning placement, badge separation and simultaneous decisions. Geometry checks do not verify actual rendering, game performance, camera ownership or visibility on a TV.
