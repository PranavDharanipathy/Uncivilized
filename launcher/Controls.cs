// Two controls that Windows does not provide ready made: a switch you can drag, and a scroll area that glides.
using System;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Animation;
using System.Windows.Shapes;

namespace MonkeySimulator
{
    /// <summary>On / off switch. Click it, press Space, or drag the knob: where you let go decides. Screen readers see a toggle button.</summary>
    sealed class Switch : ToggleButton
    {
        const double W = 46, H = 26, Travel = W - H;
        static readonly Color Off = Color.FromArgb(0x38, 255, 255, 255), On = Color.FromRgb(0xff, 0xc8, 0x3d);
        readonly TranslateTransform knob = new TranslateTransform();
        readonly SolidColorBrush track = new SolidColorBrush(Off);
        double grabX, startX;
        bool dragging;

        public Switch(bool on, Style focus)
        {
            Width = W; Height = H; Cursor = Cursors.Hand; FocusVisualStyle = focus; IsChecked = on;
            Template = new ControlTemplate(typeof(ToggleButton)) { VisualTree = new FrameworkElementFactory(typeof(ContentPresenter)) };
            var face = new Grid { Background = Brushes.Transparent };
            face.Children.Add(new Rectangle { RadiusX = H / 2, RadiusY = H / 2, Fill = track });
            face.Children.Add(new Ellipse { Width = H - 6, Height = H - 6, Margin = new Thickness(3, 0, 0, 0), HorizontalAlignment = HorizontalAlignment.Left,
                Fill = Brushes.White, RenderTransform = knob });
            Content = face;
            Settle(false);
            Checked += delegate { Settle(true); };
            Unchecked += delegate { Settle(true); };
        }
        void Settle(bool animate)
        {
            bool on = IsChecked == true;
            var t = TimeSpan.FromMilliseconds(animate ? 140 : 0);
            knob.BeginAnimation(TranslateTransform.XProperty, new DoubleAnimation(on ? Travel : 0, t) { EasingFunction = new CubicEase { EasingMode = EasingMode.EaseOut } });
            track.BeginAnimation(SolidColorBrush.ColorProperty, new ColorAnimation(on ? On : Off, t));
        }
        protected override void OnMouseLeftButtonDown(MouseButtonEventArgs e)
        {
            base.OnMouseLeftButtonDown(e);
            grabX = e.GetPosition(this).X; startX = IsChecked == true ? Travel : 0; dragging = false;
        }
        protected override void OnMouseMove(MouseEventArgs e)
        {
            base.OnMouseMove(e);
            if (!IsMouseCaptured || e.LeftButton != MouseButtonState.Pressed) return;
            double dx = e.GetPosition(this).X - grabX;
            if (!dragging && Math.Abs(dx) < SystemParameters.MinimumHorizontalDragDistance) return;
            dragging = true;
            knob.BeginAnimation(TranslateTransform.XProperty, null);
            knob.X = Math.Max(0, Math.Min(Travel, startX + dx));
        }
        protected override void OnMouseLeftButtonUp(MouseButtonEventArgs e)
        {
            if (!dragging) { base.OnMouseLeftButtonUp(e); return; }
            bool on = knob.X > Travel / 2;
            dragging = false; e.Handled = true; IsPressed = false; ReleaseMouseCapture();
            if (on == (IsChecked == true)) Settle(true); else IsChecked = on;
        }
    }

    /// <summary>A scroll area where the wheel and touchpad glide instead of jumping. Dragging the bar, keys and touch work as usual.</summary>
    sealed class SmoothScroll : ScrollViewer
    {
        double target;
        bool gliding;

        public SmoothScroll()
        {
            VerticalScrollBarVisibility = ScrollBarVisibility.Auto; HorizontalScrollBarVisibility = ScrollBarVisibility.Disabled;
            PanningMode = PanningMode.VerticalOnly; Focusable = false;
        }
        protected override void OnMouseWheel(MouseWheelEventArgs e)
        {
            if (ScrollableHeight <= 0) return;
            e.Handled = true;
            double lines = SystemParameters.WheelScrollLines < 0 ? ViewportHeight / 32 : SystemParameters.WheelScrollLines;   // the user's own wheel setting
            target = Math.Max(0, Math.Min(ScrollableHeight, (gliding ? target : VerticalOffset) - e.Delta / 120.0 * lines * 32));
            if (!gliding) { gliding = true; CompositionTarget.Rendering += Glide; }
        }
        void Glide(object sender, EventArgs e)
        {
            double left = target - VerticalOffset;
            bool takenOver = Mouse.LeftButton == MouseButtonState.Pressed;   // the bar is being dragged
            if (Math.Abs(left) < 0.5 || takenOver)
            {
                if (!takenOver) ScrollToVerticalOffset(target);
                gliding = false; CompositionTarget.Rendering -= Glide;
                return;
            }
            ScrollToVerticalOffset(VerticalOffset + left * 0.22);
        }
    }
}
