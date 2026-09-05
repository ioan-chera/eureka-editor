//------------------------------------------------------------------------
//  MAC OS X NATIVE C-STYLE CALLS TO BE ACCESSED FROM THE MAIN PROGRAM
//------------------------------------------------------------------------
//
//  Eureka DOOM Editor
//
//  Copyright (C) 2026      Ioan Chera
//  Copyright (C) 2001-2013 Andrew Apted
//  Copyright (C) 1997-2003 André Majorel et al
//
//  This program is free software; you can redistribute it and/or
//  modify it under the terms of the GNU General Public License
//  as published by the Free Software Foundation; either version 2
//  of the License, or (at your option) any later version.
//
//  This program is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU General Public License for more details.
//
//------------------------------------------------------------------------
//
//  Based on Yadex which incorporated code from DEU 5.21 that was put
//  in the public domain in 1994 by Raphaël Quinet and Brendon Wyber.
//
//------------------------------------------------------------------------

//
// Module by Ioan Chera
//

#ifdef __APPLE__

#include "m_parse.h"
#include "m_strings.h"
#import <Cocoa/Cocoa.h>
#include "OSXCalls.h"


//
// OSX_UserDomainDirectory
//
// Returns the directory where to save configs
//
fs::path OSX_UserDomainDirectory(macOSDirType dirtype, const char *subdir)
{
   @autoreleasepool {
      NSSearchPathDirectory spd;
      switch (dirtype)
      {
	      case macOSDirType::library:
            spd = NSLibraryDirectory;
            break;
            
	      case macOSDirType::libraryAppSupport:
            spd = NSApplicationSupportDirectory;
            break;
            
	      case macOSDirType::libraryCache:
            spd = NSCachesDirectory;
            break;
      }
      
      NSArray *paths = NSSearchPathForDirectoriesInDomains(spd, NSUserDomainMask, YES);
      if([paths count] <= 0)
         return "."; // shouldn't normally occur
      
      NSString *retDir = [paths objectAtIndex:0];
      if(subdir)
         retDir = [retDir stringByAppendingPathComponent:[NSString stringWithCString:subdir encoding:NSUTF8StringEncoding]];
      
      return [retDir cStringUsingEncoding:NSUTF8StringEncoding];
   }
}

//
// Sets the represented file for a given NSWindow and restores the title.
// Passing nullptr as filename removes the represented file (and thus the icon).
// The window parameter is the native handle obtained via fl_xid().
//
void OSX_SetWindowRepresentedFile(void *window, const char *filename, const char *title)
{
   if (!window)
      return;

   @autoreleasepool {
      NSWindow *win = (__bridge NSWindow *)window;

      if (filename && filename[0])
      {
         NSString *path = [NSString stringWithUTF8String:filename];
         NSURL *url = [NSURL fileURLWithPath:path];
         
         [win setRepresentedURL:url];
      }
      else
      {
         [win setRepresentedURL:nil];
      }

      if (title)
      {
         NSString *nsTitle = [NSString stringWithUTF8String:title];
         [win setTitle:nsTitle];
      }
   }
}

// Marks the NSWindow as edited or not, showing the unsaved indicator on macOS.
void OSX_SetWindowDocumentEdited(void *window, bool edited)
{
   if (!window)
      return;

   @autoreleasepool {
      NSWindow *win = (__bridge NSWindow *)window;
      [win setDocumentEdited:edited ? YES : NO];
   }
}

void OSX_RunMacBundle(const fs::path &appPath, const SString &testingCommandLine,
                      const std::vector<SString> &args,
                      std::function<void(const SString &description,
                                            const SString &failureReason)> errorCallback)
{
    @autoreleasepool
    {
        auto configuration = [NSWorkspaceOpenConfiguration configuration];
        TokenWordParse parse(testingCommandLine, false);
        NSMutableArray<NSString *> *array = [NSMutableArray array];
        SString arg;
        while(parse.getNext(arg))
            [array addObject:[NSString stringWithUTF8String:arg.c_str()]];
        for(const SString &arg : args)
            [array addObject:[NSString stringWithUTF8String:arg.c_str()]];
        configuration.arguments = array;

        // Needed to avoid macOS specific alerts, as we show them ourselves.
        configuration.promptsUserIfNeeded = NO;

        auto url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:appPath.c_str()]];
        [[NSWorkspace sharedWorkspace] openApplicationAtURL:url configuration:configuration
                                        completionHandler:^(NSRunningApplication * _Nullable app,
                                                            NSError * _Nullable error)
         {
            if(!app && error && errorCallback)
            {
                const SString description = [error.localizedDescription UTF8String];
                const SString failureReason = [error.localizedFailureReason UTF8String];
                errorCallback(description, failureReason);
            }
            else
                errorCallback("", "");  // no info means valid!
        }];
    }
}

#endif
