package com.potop.wreckingball;

import org.libsdl.app.SDLActivity;

// SDL's activity runs the program (libmain.so's main); here only its end
public class WreckingBallActivity extends SDLActivity
{
	@Override
	protected void onDestroy()
	{
		boolean finishing = isFinishing();

		super.onDestroy();
		// The process with it: kept, the next start would find the C
		// code's static variables as this one left them
		if (finishing)
		{
			System.exit(0);
		}
	}
}
