#include "ysjoyreader.h"
int main()
{
    YsJoyReader joystick[1]; int n=0;
    // This binary is a link probe, not a simulator or a hardware test.
    if(YsJoyReaderSetUpJoystick(n,joystick,1)==1) joystick[0].Read();
    return 0;
}
