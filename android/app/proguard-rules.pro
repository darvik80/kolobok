# Keep SDL3 Java glue
-keep class org.libsdl.app.** { *; }
-keep class dev.cogitor.kolobok.** { *; }

# Play In-App Updates (library ships consumer rules; keep a safety net for minify)
-keep class com.google.android.play.core.** { *; }
-dontwarn com.google.android.play.core.**
