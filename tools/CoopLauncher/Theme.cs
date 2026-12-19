using System;
using System.Windows;
using System.Windows.Markup;
using System.Windows.Media;

namespace ZeroHourCoopLauncher
{
    // GenLauncher-style look: dark bronze backdrop, 2px gold frames, square corners, black panels.
    public static class Theme
    {
        public static readonly SolidColorBrush BgWindow    = Freeze("#0A0703");
        public static readonly SolidColorBrush BgCard      = Freeze("#C7000000");
        public static readonly SolidColorBrush BgCardAlt   = Freeze("#99000000");
        public static readonly SolidColorBrush BgInput     = Freeze("#B3000000");
        public static readonly SolidColorBrush BorderSub   = Freeze("#6B5200");
        public static readonly SolidColorBrush BorderFocus = Freeze("#FFD24A");
        public static readonly SolidColorBrush Gold        = Freeze("#E8B400");
        public static readonly SolidColorBrush GoldLight   = Freeze("#FFD24A");
        public static readonly SolidColorBrush TitleGold   = Freeze("#F2C200");
        public static readonly SolidColorBrush TextPrimary = Freeze("#FFFFFF");
        public static readonly SolidColorBrush TextSoft    = Freeze("#E9E2CF");
        public static readonly SolidColorBrush TextMuted   = Freeze("#B9AE94");
        public static readonly SolidColorBrush AccentGold  = Freeze("#FFD24A");
        public static readonly SolidColorBrush AccentGreen = Freeze("#8FE06A");
        public static readonly SolidColorBrush AccentRed   = Freeze("#FF6B5A");
        public static readonly SolidColorBrush AccentOrange = Freeze("#FF9D4A");
        public static readonly SolidColorBrush AccentBlue  = Freeze("#8FE06A");

        public static readonly FontFamily TitleFont = new FontFamily("Russo One, Segoe UI Black, Segoe UI");

        public static Brush WindowBackground()
        {
            var b = new RadialGradientBrush
            {
                Center = new Point(0.3, 0.7),
                GradientOrigin = new Point(0.3, 0.7),
                RadiusX = 0.9,
                RadiusY = 0.9
            };
            b.GradientStops.Add(new GradientStop((Color)ColorConverter.ConvertFromString("#4A3410"), 0.0));
            b.GradientStops.Add(new GradientStop((Color)ColorConverter.ConvertFromString("#1C1306"), 0.45));
            b.GradientStops.Add(new GradientStop((Color)ColorConverter.ConvertFromString("#0A0703"), 1.0));
            b.Freeze();
            return b;
        }

        private static SolidColorBrush Freeze(string hex)
        {
            var b = new SolidColorBrush((Color)ColorConverter.ConvertFromString(hex));
            b.Freeze();
            return b;
        }

        public static ResourceDictionary BuildResourceDictionary()
        {
            const string xaml = @"
<ResourceDictionary xmlns=""http://schemas.microsoft.com/winfx/2006/xaml/presentation""
                    xmlns:x=""http://schemas.microsoft.com/winfx/2006/xaml"">

  <SolidColorBrush x:Key=""Gold"" Color=""#E8B400""/>
  <SolidColorBrush x:Key=""GoldLight"" Color=""#FFD24A""/>
  <SolidColorBrush x:Key=""GoldDim"" Color=""#6B5200""/>
  <SolidColorBrush x:Key=""PanelBlack"" Color=""#C7000000""/>
  <SolidColorBrush x:Key=""InputBlack"" Color=""#B3000000""/>
  <SolidColorBrush x:Key=""TextLight"" Color=""#FFFFFF""/>
  <SolidColorBrush x:Key=""TextMuted"" Color=""#B9AE94""/>

  <!-- Standard GenLauncher button: black, 2px gold frame, white uppercase text -->
  <Style x:Key=""GoldButton"" TargetType=""Button"">
    <Setter Property=""Background"" Value=""#C7000000""/>
    <Setter Property=""Foreground"" Value=""#FFFFFF""/>
    <Setter Property=""BorderBrush"" Value=""#E8B400""/>
    <Setter Property=""BorderThickness"" Value=""2""/>
    <Setter Property=""FontSize"" Value=""14""/>
    <Setter Property=""FontWeight"" Value=""Medium""/>
    <Setter Property=""Padding"" Value=""14,0""/>
    <Setter Property=""Cursor"" Value=""Hand""/>
    <Setter Property=""Template"">
      <Setter.Value>
        <ControlTemplate TargetType=""Button"">
          <Border x:Name=""bd"" Background=""{TemplateBinding Background}"" BorderBrush=""{TemplateBinding BorderBrush}"" BorderThickness=""{TemplateBinding BorderThickness}"" Padding=""{TemplateBinding Padding}"">
            <ContentPresenter HorizontalAlignment=""Center"" VerticalAlignment=""Center""/>
          </Border>
          <ControlTemplate.Triggers>
            <Trigger Property=""IsMouseOver"" Value=""True"">
              <Setter TargetName=""bd"" Property=""BorderBrush"" Value=""#FFD24A""/>
              <Setter Property=""Foreground"" Value=""#FFD24A""/>
            </Trigger>
            <Trigger Property=""IsPressed"" Value=""True""><Setter TargetName=""bd"" Property=""Background"" Value=""#40E8B400""/></Trigger>
            <Trigger Property=""IsEnabled"" Value=""False"">
              <Setter TargetName=""bd"" Property=""BorderBrush"" Value=""#6B5200""/>
              <Setter Property=""Foreground"" Value=""#8A826F""/>
            </Trigger>
          </ControlTemplate.Triggers>
        </ControlTemplate>
      </Setter.Value>
    </Setter>
  </Style>

  <!-- Highlighted main action (Start match, Reconnect) -->
  <Style x:Key=""GoldPrimary"" TargetType=""Button"" BasedOn=""{StaticResource GoldButton}"">
    <Setter Property=""Background"" Value=""#38E8B400""/>
    <Setter Property=""BorderBrush"" Value=""#FFD24A""/>
    <Setter Property=""FontSize"" Value=""15""/>
  </Style>

  <!-- Active tab -->
  <Style x:Key=""GoldTabActive"" TargetType=""Button"" BasedOn=""{StaticResource GoldButton}"">
    <Setter Property=""Background"" Value=""#24E8B400""/>
    <Setter Property=""BorderBrush"" Value=""#FFD24A""/>
    <Setter Property=""Foreground"" Value=""#FFD24A""/>
  </Style>

  <!-- Old style keys, mapped to the new look so every dialog matches -->
  <Style x:Key=""PrimaryButton"" TargetType=""Button"" BasedOn=""{StaticResource GoldPrimary}""/>
  <Style x:Key=""SecondaryButton"" TargetType=""Button"" BasedOn=""{StaticResource GoldButton}"">
    <Setter Property=""FontSize"" Value=""13""/>
  </Style>
  <Style x:Key=""SuccessButton"" TargetType=""Button"" BasedOn=""{StaticResource GoldPrimary}""/>
  <Style x:Key=""DangerButton"" TargetType=""Button"" BasedOn=""{StaticResource GoldButton}"">
    <Setter Property=""BorderBrush"" Value=""#FF9D4A""/>
  </Style>

  <Style TargetType=""TextBox"">
    <Setter Property=""Background"" Value=""#B3000000""/>
    <Setter Property=""Foreground"" Value=""#FFFFFF""/>
    <Setter Property=""CaretBrush"" Value=""#FFD24A""/>
    <Setter Property=""BorderBrush"" Value=""#E8B400""/>
    <Setter Property=""BorderThickness"" Value=""2""/>
    <Setter Property=""Padding"" Value=""6,0""/>
    <Setter Property=""MinHeight"" Value=""30""/>
    <Setter Property=""FontSize"" Value=""14""/>
    <Setter Property=""VerticalContentAlignment"" Value=""Center""/>
    <Setter Property=""Template"">
      <Setter.Value>
        <ControlTemplate TargetType=""TextBox"">
          <Border x:Name=""bd"" Background=""{TemplateBinding Background}"" BorderBrush=""{TemplateBinding BorderBrush}"" BorderThickness=""{TemplateBinding BorderThickness}"">
            <ScrollViewer x:Name=""PART_ContentHost"" Margin=""{TemplateBinding Padding}"" VerticalAlignment=""Center""/>
          </Border>
          <ControlTemplate.Triggers>
            <Trigger Property=""IsKeyboardFocused"" Value=""True""><Setter TargetName=""bd"" Property=""BorderBrush"" Value=""#FFD24A""/></Trigger>
            <Trigger Property=""IsEnabled"" Value=""False""><Setter TargetName=""bd"" Property=""Opacity"" Value=""0.5""/></Trigger>
          </ControlTemplate.Triggers>
        </ControlTemplate>
      </Setter.Value>
    </Setter>
  </Style>

  <Style TargetType=""PasswordBox"">
    <Setter Property=""Background"" Value=""#B3000000""/>
    <Setter Property=""Foreground"" Value=""#FFFFFF""/>
    <Setter Property=""CaretBrush"" Value=""#FFD24A""/>
    <Setter Property=""BorderBrush"" Value=""#E8B400""/>
    <Setter Property=""BorderThickness"" Value=""2""/>
    <Setter Property=""Padding"" Value=""6,0""/>
    <Setter Property=""MinHeight"" Value=""30""/>
    <Setter Property=""FontSize"" Value=""14""/>
    <Setter Property=""VerticalContentAlignment"" Value=""Center""/>
  </Style>

  <Style TargetType=""CheckBox"">
    <Setter Property=""Foreground"" Value=""#FFFFFF""/>
    <Setter Property=""FontSize"" Value=""14""/>
    <Setter Property=""Cursor"" Value=""Hand""/>
    <Setter Property=""VerticalContentAlignment"" Value=""Center""/>
    <Setter Property=""Template"">
      <Setter.Value>
        <ControlTemplate TargetType=""CheckBox"">
          <StackPanel Orientation=""Horizontal"" VerticalAlignment=""Center"" Background=""Transparent"">
            <Border x:Name=""box"" Width=""16"" Height=""16"" Background=""#B3000000"" BorderBrush=""#E8B400"" BorderThickness=""2"" Margin=""0,0,8,0"" VerticalAlignment=""Center"">
              <Path x:Name=""chk"" Data=""M 2,6 L 5,9 L 10,2"" Stroke=""#0A0703"" StrokeThickness=""2"" Visibility=""Collapsed""/>
            </Border>
            <ContentPresenter VerticalAlignment=""Center""/>
          </StackPanel>
          <ControlTemplate.Triggers>
            <Trigger Property=""IsChecked"" Value=""True"">
              <Setter TargetName=""box"" Property=""Background"" Value=""#E8B400""/>
              <Setter TargetName=""chk"" Property=""Visibility"" Value=""Visible""/>
            </Trigger>
            <Trigger Property=""IsMouseOver"" Value=""True""><Setter TargetName=""box"" Property=""BorderBrush"" Value=""#FFD24A""/></Trigger>
            <Trigger Property=""IsEnabled"" Value=""False""><Setter Property=""Opacity"" Value=""0.55""/></Trigger>
          </ControlTemplate.Triggers>
        </ControlTemplate>
      </Setter.Value>
    </Setter>
  </Style>

  <Style TargetType=""ComboBoxItem"">
    <Setter Property=""Background"" Value=""Transparent""/>
    <Setter Property=""Foreground"" Value=""#FFFFFF""/>
    <Setter Property=""Padding"" Value=""8,4""/>
    <Setter Property=""FontSize"" Value=""13""/>
    <Setter Property=""Template"">
      <Setter.Value>
        <ControlTemplate TargetType=""ComboBoxItem"">
          <Border x:Name=""bd"" Background=""{TemplateBinding Background}"" Padding=""{TemplateBinding Padding}"">
            <ContentPresenter/>
          </Border>
          <ControlTemplate.Triggers>
            <Trigger Property=""IsSelected"" Value=""True""><Setter TargetName=""bd"" Property=""Background"" Value=""#59E8B400""/></Trigger>
            <Trigger Property=""IsHighlighted"" Value=""True"">
              <Setter TargetName=""bd"" Property=""Background"" Value=""#33FFD24A""/>
              <Setter Property=""Foreground"" Value=""#FFD24A""/>
            </Trigger>
            <Trigger Property=""IsEnabled"" Value=""False""><Setter Property=""Foreground"" Value=""#8A826F""/></Trigger>
          </ControlTemplate.Triggers>
        </ControlTemplate>
      </Setter.Value>
    </Setter>
  </Style>

  <Style TargetType=""ComboBox"">
    <Setter Property=""Foreground"" Value=""#FFFFFF""/>
    <Setter Property=""MinHeight"" Value=""26""/>
    <Setter Property=""FontSize"" Value=""13""/>
    <Setter Property=""Cursor"" Value=""Hand""/>
    <Setter Property=""ScrollViewer.CanContentScroll"" Value=""True""/>
    <Setter Property=""Template"">
      <Setter.Value>
        <ControlTemplate TargetType=""ComboBox"">
          <Grid>
            <ToggleButton x:Name=""ToggleButton"" Focusable=""False"" ClickMode=""Press""
                          IsChecked=""{Binding IsDropDownOpen, Mode=TwoWay, RelativeSource={RelativeSource TemplatedParent}}"">
              <ToggleButton.Template>
                <ControlTemplate TargetType=""ToggleButton"">
                  <Border x:Name=""bd"" Background=""#99000000"" BorderBrush=""#E8B400"" BorderThickness=""1"">
                    <Grid>
                      <Grid.ColumnDefinitions>
                        <ColumnDefinition Width=""*""/>
                        <ColumnDefinition Width=""20""/>
                      </Grid.ColumnDefinitions>
                      <Path Grid.Column=""1"" Data=""M 0,0 L 4,4 L 8,0 Z"" Fill=""#E8B400"" HorizontalAlignment=""Center"" VerticalAlignment=""Center""/>
                    </Grid>
                  </Border>
                  <ControlTemplate.Triggers>
                    <Trigger Property=""IsMouseOver"" Value=""True""><Setter TargetName=""bd"" Property=""BorderBrush"" Value=""#FFD24A""/></Trigger>
                    <Trigger Property=""IsChecked"" Value=""True""><Setter TargetName=""bd"" Property=""BorderBrush"" Value=""#FFD24A""/></Trigger>
                  </ControlTemplate.Triggers>
                </ControlTemplate>
              </ToggleButton.Template>
            </ToggleButton>
            <ContentPresenter x:Name=""ContentSite"" IsHitTestVisible=""False""
                              Content=""{TemplateBinding SelectionBoxItem}""
                              ContentTemplate=""{TemplateBinding SelectionBoxItemTemplate}""
                              Margin=""8,3,22,3"" VerticalAlignment=""Center"" HorizontalAlignment=""Left""/>
            <Popup x:Name=""Popup"" Placement=""Bottom"" IsOpen=""{TemplateBinding IsDropDownOpen}""
                   AllowsTransparency=""True"" Focusable=""False"" PopupAnimation=""None"">
              <Grid SnapsToDevicePixels=""True"" MinWidth=""{TemplateBinding ActualWidth}"" MaxHeight=""360"">
                <Border Background=""#0D0904"" BorderBrush=""#FFD24A"" BorderThickness=""2"">
                  <ScrollViewer SnapsToDevicePixels=""True"" VerticalScrollBarVisibility=""Auto"">
                    <StackPanel IsItemsHost=""True"" KeyboardNavigation.DirectionalNavigation=""Contained""/>
                  </ScrollViewer>
                </Border>
              </Grid>
            </Popup>
          </Grid>
          <ControlTemplate.Triggers>
            <Trigger Property=""IsEnabled"" Value=""False""><Setter Property=""Opacity"" Value=""0.5""/></Trigger>
          </ControlTemplate.Triggers>
        </ControlTemplate>
      </Setter.Value>
    </Setter>
  </Style>

  <Style TargetType=""ScrollBar"">
    <Setter Property=""Width"" Value=""8""/>
    <Setter Property=""MinWidth"" Value=""8""/>
    <Setter Property=""Template"">
      <Setter.Value>
        <ControlTemplate TargetType=""ScrollBar"">
          <Grid Background=""#66000000"">
            <Track x:Name=""PART_Track"" IsDirectionReversed=""True"">
              <Track.Thumb>
                <Thumb>
                  <Thumb.Template>
                    <ControlTemplate TargetType=""Thumb"">
                      <Border Background=""#E8B400"" Margin=""1""/>
                    </ControlTemplate>
                  </Thumb.Template>
                </Thumb>
              </Track.Thumb>
            </Track>
          </Grid>
        </ControlTemplate>
      </Setter.Value>
    </Setter>
  </Style>

  <Style TargetType=""ToolTip"">
    <Setter Property=""Background"" Value=""#0D0904""/>
    <Setter Property=""Foreground"" Value=""#FFFFFF""/>
    <Setter Property=""BorderBrush"" Value=""#E8B400""/>
  </Style>

</ResourceDictionary>";
            return (ResourceDictionary)XamlReader.Parse(xaml);
        }
    }
}
