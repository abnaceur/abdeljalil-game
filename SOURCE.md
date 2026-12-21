# Building from the source checkout

Run the following command once before building. It verifies and reassembles the two parts of the sound bank, which exceeds the single-file Git limit. It stops if a different sound bank already exists.

~~~sh
python3 Tools/join_sound.py
~~~

The checkout includes the source, configuration and cooked project assets under Content. Full release installers, working models, render exports and build caches stay on the original workstation.
