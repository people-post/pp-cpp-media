// The consumer's own Objective-C++, in a project that enables C and C++ alone (CMakeLists.txt).
#import <Foundation/Foundation.h>

bool AppleFileBuilt();

bool AppleFileBuilt() {
  return [@"media" length] == 5;
}
