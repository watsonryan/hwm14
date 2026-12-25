!> @file reference.f90
!! @brief Evaluate the original Fortran wind routines on the shared input stream.
!! @author Watson

!> @brief Read six fields per row and emit wind pairs in m/s with round-trip precision.
!! A date of -1 selects magnetic local time in hours, quasi-dipole latitude and Kp.
!! Other rows use YYDDD, UT seconds, km, geodetic degrees and current three-hour ap.
!! Geographic output is ordered quiet, disturbance, total with north before east.
!! @return Normal exit at end of input or an error stop if a row cannot be read.
program reference
  use hwm14_module
  implicit none
  real(4) :: sec, alt, lat, lon, ap, q(2), d(2), t(2)
  integer :: date, status
  call inithwm()
  do
    read(*,*,iostat=status) date,sec,alt,lat,lon,ap
    if (status < 0) exit
    if (status /= 0) error stop
    if (date == -1) then
      call dwm07b(sec,lat,ap,d(1),d(2))
      write(*,'(2(es25.16e3,1x))') d
    else
      call hwm14(date,sec,alt,lat,lon,0.,0.,0.,[0.,-1.],q)
      d = 0.
      if (ap >= 0.) call dwm07(date,sec,alt,lat,lon,[0.,ap],d)
      call hwm14(date,sec,alt,lat,lon,0.,0.,0.,[0.,ap],t)
      write(*,'(6(es25.16e3,1x))') q,d,t
    end if
  end do
end program
